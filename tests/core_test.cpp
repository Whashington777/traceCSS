#include "protocol.hpp"
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main() {
    using namespace tracecss;
    Matrix m{};m.m[0][0]=m.m[1][1]=m.m[3][3]=1;float x,y;
    CHECK(project(m,{0,0,0},1280,720,x,y)&&x==640&&y==360);
    m.m[3][3]=-1;CHECK(!project(m,{0,0,0},1280,720,x,y));
    m.m[3][3]=.001f;CHECK(!project(m,{0,0,0},1280,720,x,y));
    auto a=smooth_angles({0,179,0},{0,-179,0},50);
    CHECK(angular_distance(a,{0,-179,0})<2&&angular_distance(a,{0,179,0})<1);
    CHECK(angle_to({0,0,0},{0,1,0}).y==90);
    CHECK(normalized_angles({300,800,10}).x==89);
    auto* shared=static_cast<Shared*>(mmap(nullptr,sizeof(Shared),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0));
    CHECK(shared!=MAP_FAILED);new(shared)Shared{};
    pthread_mutexattr_t attr;CHECK(pthread_mutexattr_init(&attr)==0);
    CHECK(pthread_mutexattr_setpshared(&attr,PTHREAD_PROCESS_SHARED)==0);
    CHECK(pthread_mutexattr_setrobust(&attr,PTHREAD_MUTEX_ROBUST)==0);
    CHECK(pthread_mutex_init(&shared->mutex,&attr)==0);pthread_mutexattr_destroy(&attr);
    auto child=fork();CHECK(child>=0);
    if(child==0) {if(pthread_mutex_lock(&shared->mutex)!=0)_exit(2);_exit(0);}
    int status;waitpid(child,&status,0);CHECK(WIFEXITED(status)&&WEXITSTATUS(status)==0);
    CHECK(try_lock(shared));pthread_mutex_unlock(&shared->mutex);
    CHECK(try_lock(shared));CHECK(!try_lock(shared));pthread_mutex_unlock(&shared->mutex);
    pthread_mutex_destroy(&shared->mutex);munmap(shared,sizeof(Shared));
    std::puts("PASS: projection clipping, angle wrap, cross-process robust mutex recovery");return 0;
}
