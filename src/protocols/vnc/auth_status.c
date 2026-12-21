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

#include <ctype.h>
#include <stddef.h>
#include <string.h>

/**
 * Set when a libvncclient log message reports that authentication failed.
 * guacd forks one process per connection, and the VNC client thread is the
 * only writer during rfbInitClient().
 */
static int guac_vnc_auth_failed = 0;

/**
 * Returns whether haystack contains needle, ignoring ASCII case.
 */
static int guac_vnc_contains_ignore_case(const char* haystack, const char* needle) {

    size_t needle_length;
    const char* cursor;

    if (haystack == NULL || needle == NULL)
        return 0;

    needle_length = strlen(needle);
    if (needle_length == 0)
        return 1;

    for (cursor = haystack; *cursor != '\0'; cursor++) {

        size_t i;
        for (i = 0; i < needle_length; i++) {
            unsigned char left = (unsigned char) cursor[i];
            unsigned char right = (unsigned char) needle[i];
            if (left == '\0' || tolower(left) != tolower(right))
                break;
        }

        if (i == needle_length)
            return 1;

    }

    return 0;

}

int guac_vnc_message_is_auth_failure(const char* message) {

    if (message == NULL)
        return 0;

    /* libvncclient 0.9.15 reports a rejected RFB security result this way.
     * Protocol 3.7 logs "VNC authentication failed". Protocol 3.8 logs the
     * server reason as "VNC connection failed: <reason>", and rfbConnFailed
     * uses that same prefix, so the prefix alone is not an auth failure.
     * LibVNCServer sends "password check failed!"; TigerVNC and TurboVNC
     * send "Authentication failed". */
    return guac_vnc_contains_ignore_case(message, "authentication failed")
        || guac_vnc_contains_ignore_case(message, "authentication failure")
        || guac_vnc_contains_ignore_case(message, "password check failed")
        || guac_vnc_contains_ignore_case(message, "invalid password")
        || guac_vnc_contains_ignore_case(message, "wrong password")
        || guac_vnc_contains_ignore_case(message, "invalid credential")
        || guac_vnc_contains_ignore_case(message, "login failed")
        || guac_vnc_contains_ignore_case(message, "too many tries")
        || guac_vnc_contains_ignore_case(message, "too many authentication")
        || guac_vnc_contains_ignore_case(message, "too many security failures")
        || guac_vnc_contains_ignore_case(message, "reading password failed")
        || guac_vnc_contains_ignore_case(message, "reading credential failed")
        || guac_vnc_contains_ignore_case(message, "unknown vnc authentication result");

}

void guac_vnc_note_connect_message(const char* message) {

    if (guac_vnc_message_is_auth_failure(message))
        guac_vnc_auth_failed = 1;

}

void guac_vnc_connect_failure_reset(void) {
    guac_vnc_auth_failed = 0;
}

int guac_vnc_connect_auth_failed(void) {
    return guac_vnc_auth_failed;
}
