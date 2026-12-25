/* Minimal checks: a failure prints its place and the test ends with an error. */
#ifndef CHECK_H
#define CHECK_H

#include <math.h>
#include <stdio.h>

static int check_failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);        \
            check_failures++;                                                     \
        }                                                                         \
    } while (0)

#define CHECK_EQ(actual, expected)                                                \
    do {                                                                          \
        const long long a_ = (long long)(actual), e_ = (long long)(expected);     \
        if (a_ != e_) {                                                           \
            printf("%s:%d: %s is %lld, expected %lld\n", __FILE__, __LINE__,      \
                   #actual, a_, e_);                                              \
            check_failures++;                                                     \
        }                                                                         \
    } while (0)

#define CHECK_NEAR(actual, expected, tolerance)                                   \
    do {                                                                          \
        const double a_ = (double)(actual), e_ = (double)(expected);              \
        if (!(fabs(a_ - e_) <= (tolerance))) {                                    \
            printf("%s:%d: %s is %g, expected %g\n", __FILE__, __LINE__, #actual, \
                   a_, e_);                                                       \
            check_failures++;                                                     \
        }                                                                         \
    } while (0)

#define CHECK_RESULT() (check_failures == 0 ? 0 : 1)

#endif
