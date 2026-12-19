#pragma once

#if defined(__linux__) && defined(__x86_64__)
asm(".symver atan2f,atan2f@GLIBC_2.2.5");
asm(".symver remainderf,remainderf@GLIBC_2.2.5");
asm(".symver hypotf,hypotf@GLIBC_2.2.5");
asm(".symver dlopen,dlopen@GLIBC_2.2.5");
asm(".symver dlsym,dlsym@GLIBC_2.2.5");
asm(".symver dlclose,dlclose@GLIBC_2.2.5");
asm(".symver shm_open,shm_open@GLIBC_2.2.5");
asm(".symver pthread_mutex_trylock,pthread_mutex_trylock@GLIBC_2.2.5");
asm(".symver pthread_mutex_consistent,pthread_mutex_consistent@GLIBC_2.12");
asm(".symver pthread_create,pthread_create@GLIBC_2.2.5");
asm(".symver pthread_detach,pthread_detach@GLIBC_2.2.5");
#endif

#if defined(__linux__) && defined(__x86_64__)
asm(".symver fmodf,fmodf@GLIBC_2.2.5");
asm(".symver strtol,strtol@GLIBC_2.2.5");
#endif

#if defined(__linux__) && defined(__x86_64__)
asm(".symver acosf,acosf@GLIBC_2.2.5");
asm(".symver sqrtf,sqrtf@GLIBC_2.2.5");
asm(".symver __isoc23_sscanf,sscanf@GLIBC_2.2.5");
#endif
