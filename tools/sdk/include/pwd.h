/* pwd.h: there are no users */
#ifndef _PWD_H_
#define _PWD_H_
#include <sys/types.h>
struct passwd { char *pw_name, *pw_passwd; uid_t pw_uid; gid_t pw_gid; char *pw_comment, *pw_gecos, *pw_dir, *pw_shell; };
#ifdef __cplusplus
extern "C" {
#endif
struct passwd *getpwuid(uid_t u); struct passwd *getpwnam(const char *n); struct passwd *getpwent(void); void setpwent(void); void endpwent(void);
#ifdef __cplusplus
}
#endif
#endif
