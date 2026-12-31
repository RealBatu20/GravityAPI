// SPDX-License-Identifier: MIT
// Compiled with every warning as an error: mods should not see any from this header.
#include <gravityapi/gravityapi.hpp>
int main() { gravity::Connection c; return c.open("test.header") ? 1 : 0; }
