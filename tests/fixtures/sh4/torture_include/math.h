#ifndef DREAMBLAST_TORTURE_MATH_H
#define DREAMBLAST_TORTURE_MATH_H
double fabs(double value);
double floor(double value);
double ceil(double value);
double sqrt(double value);
double sin(double value);
double cos(double value);
double tan(double value);
double pow(double left, double right);
double log(double value);
double exp(double value);
float fabsf(float value);
float sqrtf(float value);
#define HUGE_VAL (__builtin_huge_val())
#define HUGE_VALF (__builtin_huge_valf())
#endif
