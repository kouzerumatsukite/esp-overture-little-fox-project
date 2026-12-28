// Camera attachment, keyframed flash, and transparency in the exported scene player.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fox_art.h"

static const FoxKey camera[] = {
  {.t=0,.s=256,.ease=FOX_EVEN}, {.t=1000,.x=40*256,.y=8*256,.s=512,.z=512}
};
static const FoxKey keys[] = {
  {.t=0,.x=32*256,.y=24*256,.s=256,.o=255,.ease=FOX_EVEN},
  {.t=1000,.x=40*256,.y=24*256,.s=256,.o=255,.white=255,.transparent=255}
};
static const FoxItem items[] = {
  {.key=keys,.on=-1,.trigger=-1,.depth=256,.keys=2,.kind=FOX_ART},
  {.key=keys,.on=-1,.trigger=-1,.depth=256,.keys=2,.kind=FOX_ART,.screen=1}
};
static const FoxScene scene = {.w=128,.h=48,.zoom=256,.ms=1000,.items=2,.cams=2,.follow=-1,.item=items,.cam=camera};
static FoxSprite got[2];
static void capture(const FoxSprite *s, void *unused) { (void)unused; got[s->item]=*s; }

int main(void) {
  FoxPlayer p; fox_begin(&p,&scene,0);
  fox_draw(&p,500,capture,NULL);
  assert(got[0].white==127 && got[1].white==127);
  assert(got[0].transparent==127 && got[1].transparent==127);
  assert(got[0].x!=got[1].x && got[0].size!=got[1].size);
  assert(got[1].x==36*256 && got[1].y==24*256 && got[1].size==256);
  assert(got[1].cam_x==0 && got[1].cam_y==0 && got[1].cam_z==0 && got[1].cam_s==256);
  fox_draw(&p,0,capture,NULL);
  assert(got[0].white==0 && got[0].transparent==0 && got[0].x==got[1].x);
  fox_draw(&p,1000,capture,NULL);
  assert(got[1].white==255 && got[1].transparent==255);
  // A transparent source pixel beside an opaque one stays transparent even at 100% flash.
  static const uint32_t pixels[]={0x00000002};
  static const FoxPic pic={.w=2,.h=1};
  static const FoxArt a={.pixels=pixels,.fine=1};
  const int64_t m[]={65536,0,0,65536,0,0};
  uint8_t out[]={27,27};
  const FoxPen_ g={&a,out,2,0,1};
  fox_blit_(&g,&pic,m,255,NULL,0); assert(out[0]==2 && out[1]==27);
  fox_blit_(&g,&pic,m,255,NULL,255); assert(out[0]==255 && out[1]==27);
  static const fox_u16 palette[]={0,0,0xF800};
  const FoxArt rgb={.pixels=pixels,.palette=palette,.fine=1};
  uint16_t color[]={0,0x07E0};
  const FoxPen_ pen={&rgb,color,2,0,1};
  fox_blit_(&pen,&pic,m,255,NULL,0); assert(color[0]==0xF800 && color[1]==0x07E0);
  fox_blit_(&pen,&pic,m,255,NULL,255); assert(color[0]==0xFFFF && color[1]==0x07E0);
  puts("scene controls: camera, interpolation, grayscale, RGB565 and transparent pixels OK");
}
