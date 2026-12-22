#pragma once

/* Handle a single command line (newline stripped).
 * Unknown or malformed commands are rejected silently (logged at WARN). */
void ble_proto_handle(const char *line);
