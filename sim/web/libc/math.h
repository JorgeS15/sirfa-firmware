#ifndef WEB_MATH_H
#define WEB_MATH_H
#define NAN __builtin_nanf("")
#define fabs __builtin_fabs
#define fabsf __builtin_fabsf
#define sqrt __builtin_sqrt
double sin(double x);
double pow(double x, double y);
double log10(double x);
double round(double x);
float roundf(float x);
static inline double fmin(double a, double b) { return a < b ? a : b; }
static inline double fmax(double a, double b) { return a > b ? a : b; }
#endif
