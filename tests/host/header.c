/* SPDX-License-Identifier: MIT
 * The C header is C. */
#include <gravityapi/gravityapi.h>
int gravityapi_header_is_c(void) { GravityZoneDesc z = {0}; z.struct_size = sizeof z; return (int)z.struct_size; }
