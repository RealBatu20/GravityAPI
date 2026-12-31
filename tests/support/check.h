// SPDX-License-Identifier: MIT
#pragma once
#include <cstdio>
#include <cstdlib>
inline int gChecks = 0, gFails = 0;
#define CHECK(...) do { gChecks++; if (!(__VA_ARGS__)) { gFails++; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #__VA_ARGS__); } } while (0)
#define NEAR(a, b, e) do { gChecks++; const double x_ = (a), y_ = (b); if (!(std::abs(x_ - y_) <= (e))) { gFails++; std::printf("FAIL %s:%d %s = %.6f, wanted %.6f\n", __FILE__, __LINE__, #a, x_, y_); } } while (0)
inline int report(const char *what) { std::printf("%s: %d checks, %d failed\n", what, gChecks, gFails); return gFails ? 1 : 0; }
