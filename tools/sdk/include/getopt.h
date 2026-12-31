/* getopt.h, as newlib has it */
#ifndef CMM2W_GETOPT_H
#define CMM2W_GETOPT_H
#include <unistd.h>
#define no_argument 0
#define required_argument 1
#define optional_argument 2
struct option { const char *name; int has_arg; int *flag; int val; };
#ifdef __cplusplus
extern "C" {
#endif
extern int optreset;
int getopt_long(int argc, char *const argv[], const char *o, const struct option *l, int *which);
int getopt_long_only(int argc, char *const argv[], const char *o, const struct option *l, int *which);
#ifdef __cplusplus
}
#endif
#endif
