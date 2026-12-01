/*
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 */

#include <CUnit/CUnit.h>
#include <guacamole/client.h>
#include <guacamole/protocol.h>
#include <guacamole/socket.h>
#include <guacamole/timestamp.h>
#include <guacamole/user.h>

#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

/**
 * The "error" instruction which every user of a client is expected to receive
 * when that client is aborted with GUAC_PROTOCOL_STATUS_UPSTREAM_NOT_FOUND.
 */
#define ABORT_TEST_ERROR "5.error,18.Aborted. See logs.,3.519;"

/**
 * The maximum number of milliseconds to wait for another thread to reach an
 * expected state before the test is considered to have failed.
 */
#define ABORT_TEST_TIMEOUT 5000

/**
 * The number of milliseconds given to a thread that has begun aborting a
 * client to reach the point at which it must wait for the promotion of pending
 * users.
 */
#define ABORT_TEST_SETTLE_TIME 100

/**
 * The number of milliseconds to wait before freeing a client. The timer
 * callback which promotes pending users still uses the client briefly after
 * promotion has completed, and guac_client_free() does not wait for that
 * callback to return. This MUST remain well below the interval at which the
 * callback runs, such that the client is freed before the callback runs again.
 */
#define ABORT_TEST_FREE_DELAY 20

/**
 * A client having exactly one user, whose socket is the write end of a pipe.
 */
typedef struct abort_test {

    /**
     * The client under test.
     */
    guac_client* client;

    /**
     * The only user of the client.
     */
    guac_user* user;

    /**
     * The read end of the pipe that the user's socket writes to.
     */
    int read_fd;

    /**
     * Non-zero once the join pending handler of the client has started.
     */
    atomic_int handler_started;

    /**
     * Non-zero once the thread aborting the client is about to do so.
     */
    atomic_int abort_started;

    /**
     * Non-zero once the client has been aborted.
     */
    atomic_int abort_finished;

} abort_test;

/**
 * Waits until the given flag is set by another thread.
 *
 * @param flag
 *     The flag to wait for.
 *
 * @return
 *     Non-zero if the flag was set, zero if ABORT_TEST_TIMEOUT milliseconds
 *     elapsed first.
 */
static int abort_test_wait_for(atomic_int* flag) {

    int waited;

    for (waited = 0; waited < ABORT_TEST_TIMEOUT; waited++) {

        if (atomic_load(flag))
            return 1;

        guac_timestamp_msleep(1);

    }

    return atomic_load(flag);

}

/**
 * Callback for guac_client_foreach_user() which counts connected users.
 *
 * @param user
 *     The connected user.
 *
 * @param data
 *     A pointer to the int holding the number of users counted so far.
 *
 * @return
 *     Always NULL.
 */
static void* abort_test_count_user(guac_user* user, void* data) {

    (*((int*) data))++;
    return NULL;

}

/**
 * Waits until the user of the given test is no longer pending.
 *
 * @param test
 *     The test whose user should be promoted.
 *
 * @return
 *     Non-zero if the user was promoted, zero if ABORT_TEST_TIMEOUT
 *     milliseconds elapsed first.
 */
static int abort_test_wait_for_promotion(abort_test* test) {

    int waited;

    for (waited = 0; waited < ABORT_TEST_TIMEOUT; waited++) {

        int connected = 0;
        guac_client_foreach_user(test->client, abort_test_count_user,
                &connected);

        if (connected)
            return 1;

        guac_timestamp_msleep(1);

    }

    return 0;

}

/**
 * Join pending handler which, like a handler that synchronizes a large
 * display, is still writing to the pending users when the client is aborted.
 *
 * @param client
 *     The client whose pending users are about to be promoted.
 *
 * @return
 *     Always zero.
 */
static int abort_test_slow_join_pending_handler(guac_client* client) {

    abort_test* test = (abort_test*) client->data;

    guac_protocol_send_name(client->pending_socket, "first");
    atomic_store(&(test->handler_started), 1);

    /* Continue only once the abort has had time to begin waiting */
    abort_test_wait_for(&(test->abort_started));
    guac_timestamp_msleep(ABORT_TEST_SETTLE_TIME);

    guac_protocol_send_name(client->pending_socket, "second");
    guac_socket_flush(client->pending_socket);

    return 0;

}

/**
 * Thread which aborts the client of the given test.
 *
 * @param data
 *     A pointer to the abort_test whose client should be aborted.
 *
 * @return
 *     Always NULL.
 */
static void* abort_test_abort_thread(void* data) {

    abort_test* test = (abort_test*) data;

    atomic_store(&(test->abort_started), 1);

    guac_client_abort(test->client, GUAC_PROTOCOL_STATUS_UPSTREAM_NOT_FOUND,
            "Aborted by test.");

    atomic_store(&(test->abort_finished), 1);

    return NULL;

}

/**
 * Allocates a client, and joins one user to it. The user is pending when this
 * function returns.
 *
 * @param test
 *     The test to initialize.
 *
 * @param join_pending_handler
 *     The join pending handler of the client, or NULL if pending users should
 *     be promoted without any synchronization.
 */
static void abort_test_init(abort_test* test,
        guac_client_join_pending_handler* join_pending_handler) {

    int fd[2];

    atomic_init(&(test->handler_started), 0);
    atomic_init(&(test->abort_started), 0);
    atomic_init(&(test->abort_finished), 0);

    /* Nothing is ever written to the pipe beyond what fits in its buffer, so
     * reading from it never needs to block */
    CU_ASSERT_EQUAL_FATAL(pipe(fd), 0);
    CU_ASSERT_EQUAL_FATAL(fcntl(fd[0], F_SETFL, O_NONBLOCK), 0);
    test->read_fd = fd[0];

    test->client = guac_client_alloc();
    CU_ASSERT_PTR_NOT_NULL_FATAL(test->client);
    test->client->data = test;
    test->client->join_pending_handler = join_pending_handler;

    test->user = guac_user_alloc();
    CU_ASSERT_PTR_NOT_NULL_FATAL(test->user);
    test->user->client = test->client;
    test->user->owner = 1;

    test->user->socket = guac_socket_open(fd[1]);
    CU_ASSERT_PTR_NOT_NULL_FATAL(test->user->socket);

    CU_ASSERT_EQUAL_FATAL(guac_client_add_user(test->client, test->user,
                0, NULL), 0);

}

/**
 * Verifies that the user of the given test has received exactly the given
 * instructions, then frees the client and its user.
 *
 * @param test
 *     The test to verify and free.
 *
 * @param expected
 *     Everything the user is expected to have received.
 */
static void abort_test_verify_and_free(abort_test* test,
        const char* expected) {

    char buffer[1024];
    int offset = 0;
    int numread;

    /* Read everything received by the user */
    while ((numread = read(test->read_fd, &(buffer[offset]),
                    sizeof(buffer) - offset - 1)) > 0) {
        offset += numread;
    }

    buffer[offset] = '\0';

    CU_ASSERT_STRING_EQUAL(buffer, expected);

    /* The callback which promoted the user may not have returned yet */
    guac_timestamp_msleep(ABORT_TEST_FREE_DELAY);

    guac_client_remove_user(test->client, test->user);
    guac_socket_free(test->user->socket);
    guac_user_free(test->user);
    guac_client_free(test->client);

    close(test->read_fd);

}

/**
 * Test which verifies that a user receives the error exactly once if the
 * client is aborted while that user is still pending.
 */
void test_client__abort_pending_user() {

    abort_test test;
    abort_test_init(&test, NULL);

    guac_client_abort(test.client, GUAC_PROTOCOL_STATUS_UPSTREAM_NOT_FOUND,
            "Aborted by test.");

    abort_test_verify_and_free(&test, ABORT_TEST_ERROR);

}

/**
 * Test which verifies that a user receives the error exactly once if the
 * client is aborted after that user has been promoted.
 */
void test_client__abort_promoted_user() {

    abort_test test;
    abort_test_init(&test, NULL);

    CU_ASSERT_FATAL(abort_test_wait_for_promotion(&test));

    guac_client_abort(test.client, GUAC_PROTOCOL_STATUS_UPSTREAM_NOT_FOUND,
            "Aborted by test.");

    abort_test_verify_and_free(&test, ABORT_TEST_ERROR);

}

/**
 * Test which verifies that aborting a client while a user is being promoted
 * completes, and that the user receives the error exactly once, following
 * everything written by the join pending handler.
 */
void test_client__abort_during_promotion() {

    pthread_t thread;

    abort_test test;
    abort_test_init(&test, abort_test_slow_join_pending_handler);

    CU_ASSERT_FATAL(abort_test_wait_for(&(test.handler_started)));

    CU_ASSERT_EQUAL_FATAL(pthread_create(&thread, NULL,
                abort_test_abort_thread, &test), 0);

    /* The client and user cannot be freed if the abort never returns */
    CU_ASSERT_FATAL(abort_test_wait_for(&(test.abort_finished)));
    pthread_join(thread, NULL);

    abort_test_verify_and_free(&test,
            "4.name,5.first;"
            "4.name,6.second;"
            ABORT_TEST_ERROR);

}
