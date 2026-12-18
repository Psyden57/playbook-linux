#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sched.h>
static double now_ms(void){struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);return ts.tv_sec*1000.0+ts.tv_nsec/1e6;}
static uint32_t xst=0x1234567;
static uint32_t rnd32(void){uint32_t x=xst;x^=x<<13;x^=x>>17;x^=x<<5;xst=x;return x;}
static uint32_t *make(size_t n,int bias){
    uint32_t *p=malloc(n*4), *idx=malloc(n*4);
    size_t i;
    for(i=0;i<n;i++) idx[i]=i;
    for(i=n-1;i>0;i--){
        size_t j;
        if(bias) j = (rnd32() & 0x7fff) % (i+1); /* RAND_MAX=32767 */
        else j = (uint64_t)rnd32() * (i+1) >> 32; /* uniform 32-bit */
        uint32_t t=idx[i]; idx[i]=idx[j]; idx[j]=t;
    }
    for(i=0;i+1<n;i++) p[idx[i]]=idx[i+1];
    p[idx[n-1]]=idx[0];
    free(idx);
    return p;
}
static double chase(volatile uint32_t *p,size_t steps){
    size_t i=0,k; double t0=now_ms();
    for(k=0;k<steps;k++) i=p[i];
    double ms=now_ms()-t0;
    return ms*1e6/steps + (i==0xffffffff?1:0);
}
int main(int argc,char**argv){
    cpu_set_t s; CPU_ZERO(&s); CPU_SET(0,&s); sched_setaffinity(0,sizeof s,&s);
    static const size_t szs[]={4<<20,64<<20};
    for(int si=0;si<2;si++){
        size_t n=szs[si]/4;
        for(int b=0;b<2;b++){
            uint32_t *p=make(n,b);
            if(!p){printf("alloc fail\n");continue;}
            printf("%zuK %s: %.1f ns/access\n", szs[si]>>10, b?"qnx-biased":"uniform", chase(p, 2u<<20));
            free(p);
        }
    }
    return 0;
}
