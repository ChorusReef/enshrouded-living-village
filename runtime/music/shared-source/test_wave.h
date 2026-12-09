/* Test-owned, all-zero PCM. Never contains game audio or a musical signal. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static void test_put16(unsigned char*p,uint16_t v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void test_put32(unsigned char*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void test_silence(const wchar_t*path,unsigned ms){
 uint32_t bytes=ms*96;unsigned char h[44]={0},zero[4096]={0};
 memcpy(h,"RIFF",4);test_put32(h+4,36+bytes);memcpy(h+8,"WAVEfmt ",8);test_put32(h+16,16);test_put16(h+20,1);test_put16(h+22,1);test_put32(h+24,48000);test_put32(h+28,96000);test_put16(h+32,2);test_put16(h+34,16);memcpy(h+36,"data",4);test_put32(h+40,bytes);
 FILE*f=_wfopen(path,L"wb");assert(f);assert(fwrite(h,1,sizeof h,f)==sizeof h);
 while(bytes){size_t n=bytes<sizeof zero?bytes:sizeof zero;assert(fwrite(zero,1,n,f)==n);bytes-=(uint32_t)n;}assert(!fclose(f));
}
