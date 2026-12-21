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

#ifndef GUAC_VNC_AUTH_STATUS_H
#define GUAC_VNC_AUTH_STATUS_H

/**
 * Clears the authentication-failure flag recorded from libvncclient log
 * messages. Call this before each connection attempt.
 */
void guac_vnc_connect_failure_reset(void);

/**
 * Returns whether the most recent libvncclient log messages reported that the
 * VNC server rejected authentication.
 *
 * libvncclient does not return a structured error from rfbInitClient(). The
 * failure reason is only available in the messages passed to rfbClientLog and
 * rfbClientErr.
 *
 * @return
 *     Non-zero if the last connection attempt failed authentication, zero
 *     otherwise.
 */
int guac_vnc_connect_auth_failed(void);

/**
 * Records an authentication failure found in a libvncclient log message.
 *
 * @param message
 *     The formatted log message, or NULL.
 */
void guac_vnc_note_connect_message(const char* message);

/**
 * Returns whether a libvncclient log message describes an authentication
 * failure rather than an unreachable server or a protocol error.
 *
 * @param message
 *     The formatted log message, or NULL.
 *
 * @return
 *     Non-zero if the message indicates an authentication failure.
 */
int guac_vnc_message_is_auth_failure(const char* message);

#endif
