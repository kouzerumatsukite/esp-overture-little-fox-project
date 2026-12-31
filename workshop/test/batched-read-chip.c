// Read-only test of the actual cache-off ROM wrapper, with aligned IRAM
// destination and DRAM staging, on a synthetic emulator flash image.
#include "board.h"
static uint32_t expect[256];
static volatile uint32_t got[258] __attribute__((section(".spare")));
static void die(unsigned code){
  print("BATCH_READ FAIL ");print_number(code,1);print("\r\n");
  for(;;)uart_pump();
}
void main_loop(void){
  for(unsigned n=4;n<=1024;n*=2)for(unsigned off=0;off<12;off+=4){
    got[0]=0xaabbccdd;got[1+n/4]=0x11223344;
    if(flash_read(0x180000u+off,expect,n))die(1);
    if(flash_read_words_batched(0x180000u+off,got+1,n))die(2);
    for(unsigned i=0;i<n/4;++i)if(got[i+1]!=expect[i])die(3);
    if(got[0]!=0xaabbccdd || got[1+n/4]!=0x11223344)die(4);
  }
  if(!flash_read_words_batched(0x180000,got,0) ||
     !flash_read_words_batched(0x180000,got,1028) ||
     !flash_read_words_batched(0x180001,got,64))die(5);
  // ROM error while cache is disabled must still restore the mapping.
  if(!flash_read_words_batched(0x400000,got,256))die(6);
  if(flash_read_words_batched(0x180000,got,256))die(7);
  print("BATCH_READ PASS\r\n");
  for(;;)uart_pump();
}
