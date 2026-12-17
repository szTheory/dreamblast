#ifndef DREAMBLAST_TORTURE_ASSERT_H
#define DREAMBLAST_TORTURE_ASSERT_H
#include <stdlib.h>
#define assert(expression) ((expression) ? (void)0 : abort())
#endif
