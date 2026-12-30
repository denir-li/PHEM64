// Stand-in for Android's liblog when running on a desktop. Set the environment variable PLOG to
// see all messages.
// 在桌面環境執行時替代 Android 的 liblog；設定環境變數 PLOG 可顯示所有訊息。
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
int __android_log_print(int p,const char*t,const char*f,...){if(p<5&&!getenv("PLOG"))return 0;va_list a;va_start(a,f);fprintf(stderr,"[%s] ",t);vfprintf(stderr,f,a);fputc('\n',stderr);va_end(a);return 0;}
int __android_log_write(int p,const char*t,const char*m){return __android_log_print(p,t,"%s",m);}
