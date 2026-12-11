#include <stdio.h>
#include <dpmi.h>
#include <sys/movedata.h>
int main(void){
  __dpmi_regs r; unsigned char buf[4096]; FILE*f;
  r.x.ax=0x1130; r.h.bh=6; __dpmi_int(0x10,&r);
  dosmemget(r.x.es*16+r.x.bp,4096,buf);
  f=fopen("FONT.BIN","wb"); fwrite(buf,1,4096,f); fclose(f);
  printf("ok\n"); return 0;
}
