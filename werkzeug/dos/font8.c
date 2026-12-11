#include <stdio.h>
#include <dpmi.h>
#include <sys/movedata.h>
int main(void){
  __dpmi_regs r; unsigned char buf[2048]; FILE*f;
  r.x.ax=0x1130; r.h.bh=3; __dpmi_int(0x10,&r); dosmemget(r.x.es*16+r.x.bp,1024,buf);
  r.x.ax=0x1130; r.h.bh=4; __dpmi_int(0x10,&r); dosmemget(r.x.es*16+r.x.bp,1024,buf+1024);
  f=fopen("FONT8.BIN","wb"); fwrite(buf,1,2048,f); fclose(f); return 0;
}
