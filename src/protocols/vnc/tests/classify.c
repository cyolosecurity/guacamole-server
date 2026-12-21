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

#include "auth_status.h"

#include <CUnit/CUnit.h>

/**
 * Test which verifies libvncclient authentication failures are recognized.
 */
void test_auth_status__auth_messages() {

    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("VNC authentication failed\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("VNC authentication failed - too many tries\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("Unknown VNC authentication result: 2\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("Reading password failed\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("Reading credential failed\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("HandleARDAuth: reading credential failed\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("VNC connection failed: password check failed!\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("VNC connection failed: Authentication failed\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("VNC CONNECTION FAILED: AUTHENTICATION FAILED\n"));
    CU_ASSERT_TRUE(guac_vnc_message_is_auth_failure("VNC connection failed: Too many security failures\n"));

}

/**
 * Test which verifies unreachable servers and non-auth protocol errors are not
 * classified as authentication failures.
 */
void test_auth_status__non_auth_messages() {

    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure(NULL));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("Unable to connect to VNC server\n"));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("Couldn't convert 'vnc.example' to host address\n"));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("VNC connection failed: Server is shutting down\n"));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("VNC connection failed, but sent reason length of 2000000 exceeds limit of 1MB"));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("Unknown authentication scheme from VNC server: 99\n"));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("VNC authentication succeeded\n"));
    CU_ASSERT_FALSE(guac_vnc_message_is_auth_failure("No authentication needed\n"));

}

/**
 * Test which verifies the recorded failure is cleared before the next attempt.
 */
void test_auth_status__reset() {

    guac_vnc_connect_failure_reset();
    CU_ASSERT_FALSE(guac_vnc_connect_auth_failed());

    guac_vnc_note_connect_message("Unable to connect to VNC server\n");
    CU_ASSERT_FALSE(guac_vnc_connect_auth_failed());

    guac_vnc_note_connect_message("VNC authentication failed\n");
    CU_ASSERT_TRUE(guac_vnc_connect_auth_failed());

    guac_vnc_connect_failure_reset();
    CU_ASSERT_FALSE(guac_vnc_connect_auth_failed());

}
