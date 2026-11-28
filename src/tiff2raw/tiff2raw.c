#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#define TIFF_LE 0x4949
#define TIFF_BE 0x4D4D
#define TIFF_MAGIC 42
#define TAG_WIDTH 256
#define TAG_HEIGHT 257
#define TAG_BPS 258
#define TAG_COMPRESSION 259
#define TAG_STRIP_OFF 273
#define TAG_SPP 277
#define TAG_STRIP_CNT 279
#define TAG_PREDICTOR 317
#define TYPE_BYTE 1
#define TYPE_SHORT 3
#define TYPE_LONG 4
static uint16_t u16(const uint8_t *p,int be){return be?(((uint16_t)p[0]<<8)|p[1]):(((uint16_t)p[1]<<8)|p[0]);}
static uint32_t u32(const uint8_t *p,int be){return be?(((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3]):(((uint32_t)p[3]<<24)|((uint32_t)p[2]<<16)|((uint32_t)p[1]<<8)|p[0]);}
static uint32_t read_val(const uint8_t *b,size_t l,uint16_t t,uint32_t c,const uint8_t *v,int be){if(c==1){if(t==TYPE_BYTE)return v[0];if(t==TYPE_SHORT)return u16(v,be);if(t==TYPE_LONG)return u32(v,be);}uint32_t o=u32(v,be);if(t==TYPE_SHORT&&o+2<=l)return u16(b+o,be);if(t==TYPE_LONG&&o+4<=l)return u32(b+o,be);return 0;}
static uint8_t *read_stdin(size_t *ol){size_t c=65536,l=0;uint8_t *b=(uint8_t*)malloc(c);if(!b)return NULL;for(;;){if(l==c){c*=2;uint8_t *t=(uint8_t*)realloc(b,c);if(!t){free(b);return NULL;}b=t;}size_t n=fread(b+l,1,c-l,stdin);l+=n;if(n==0){if(ferror(stdin)){free(b);return NULL;}break;}}*ol=l;return b;}
static size_t lzw_decode(const uint8_t *src,size_t slen,uint8_t *dst,size_t dcap){int prefix[4096];uint8_t suffix[4096],stk[4096];size_t bitpos=0,dpos=0;int code_size=9,next_code=258,old_code=-1;while(bitpos+(size_t)code_size<=slen*8){uint32_t code=0;for(int i=0;i<code_size;i++){size_t bp=bitpos+i;uint8_t bit=(src[bp>>3]>>(7-(bp&7)))&1;code=(code<<1)|bit;}bitpos+=code_size;if(code==256){code_size=9;next_code=258;old_code=-1;continue;}if(code==257)break;if(old_code==-1){if(code>=256||dpos>=dcap)break;dst[dpos++]=(uint8_t)code;old_code=(int)code;continue;}int in_code=(int)code,sp=0;if(code<(uint32_t)next_code){int c=(int)code;while(c>=256&&sp<4096){stk[sp++]=suffix[c];c=prefix[c];}if(sp>=4096||dpos>=dcap)break;dst[dpos++]=(uint8_t)c;while(sp>0&&dpos<dcap)dst[dpos++]=stk[--sp];if(next_code<4096){prefix[next_code]=old_code;suffix[next_code]=(uint8_t)c;next_code++;if((next_code==511||next_code==1023||next_code==2047)&&code_size<12)code_size++;}}else if(code==(uint32_t)next_code){int c=old_code;while(c>=256&&sp<4096){stk[sp++]=suffix[c];c=prefix[c];}if(sp>=4095||dpos>=dcap)break;dst[dpos++]=(uint8_t)c;while(sp>0&&dpos<dcap)dst[dpos++]=stk[--sp];dst[dpos++]=(uint8_t)c;if(next_code<4096){prefix[next_code]=old_code;suffix[next_code]=(uint8_t)c;next_code++;if((next_code==511||next_code==1023||next_code==2047)&&code_size<12)code_size++;}}else break;old_code=in_code;}return dpos;}
int main(void){
#ifdef _WIN32
_setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
size_t len=0;uint8_t *buf=read_stdin(&len);if(!buf||len<8){free(buf);return 1;}
uint16_t en=((uint16_t)buf[0]<<8)|buf[1];int be=(en==TIFF_BE)?1:(en==TIFF_LE?0:-1);if(be<0||u16(buf+2,be)!=TIFF_MAGIC){free(buf);return 1;}
uint32_t io=u32(buf+4,be);if(io+2>len){free(buf);return 1;}uint16_t nt=u16(buf+io,be);size_t tp=io+2;if(tp+(size_t)nt*12>len){free(buf);return 1;}
uint32_t w=0,h=0,bps=8,comp=1,spp=1,pred=1,ot=0,oc=0,ov=0,ct=0,cc=0,cv=0;const uint8_t *orb=NULL;
for(uint16_t i=0;i<nt;i++){const uint8_t *e=buf+tp+(size_t)i*12;uint16_t tag=u16(e,be),ty=u16(e+2,be);uint32_t cn=u32(e+4,be);const uint8_t *v=e+8;switch(tag){case TAG_WIDTH:w=read_val(buf,len,ty,cn,v,be);break;case TAG_HEIGHT:h=read_val(buf,len,ty,cn,v,be);break;case TAG_BPS:bps=read_val(buf,len,ty,cn,v,be);break;case TAG_COMPRESSION:comp=read_val(buf,len,ty,cn,v,be);break;case TAG_SPP:spp=read_val(buf,len,ty,cn,v,be);break;case TAG_PREDICTOR:pred=read_val(buf,len,ty,cn,v,be);break;case TAG_STRIP_OFF:ot=ty;oc=cn;ov=u32(v,be);orb=v;break;case TAG_STRIP_CNT:ct=ty;cc=cn;cv=u32(v,be);break;}}
if(w==0||h==0||oc==0||(comp!=1&&comp!=5)||bps!=8||(spp!=1&&spp!=3)){fprintf(stderr,"tiff2raw: desteklenmeyen TIFF (w=%u h=%u bps=%u comp=%u spp=%u)\n",w,h,bps,comp,spp);free(buf);return 1;}
size_t raw_size=(size_t)w*(size_t)h*(size_t)spp;uint8_t *raw=(uint8_t*)malloc(raw_size);if(!raw){free(buf);return 1;}
size_t pos=0;if(oc==1){uint32_t off=read_val(buf,len,ot,1,orb,be);uint32_t cnt=(cc==1)?cv:(uint32_t)(len-off);if((size_t)off+cnt>len){free(raw);free(buf);return 1;}if(comp==1){if(cnt<raw_size){free(raw);free(buf);return 1;}memcpy(raw,buf+off,raw_size);pos=raw_size;}else{pos=lzw_decode(buf+off,cnt,raw,raw_size);}}else{size_t so=(ot==TYPE_SHORT)?2:4,sc=(ct==TYPE_SHORT)?2:4;if((size_t)ov+oc*so>len||(size_t)cv+cc*sc>len){free(raw);free(buf);return 1;}for(uint32_t s=0;s<oc;s++){uint32_t s_o=(so==2)?u16(buf+ov+s*2,be):u32(buf+ov+s*4,be);uint32_t s_c=(sc==2)?u16(buf+cv+s*2,be):u32(buf+cv+s*4,be);if((size_t)s_o+s_c>len){free(raw);free(buf);return 1;}if(comp==1){if(pos+s_c>raw_size){free(raw);free(buf);return 1;}memcpy(raw+pos,buf+s_o,s_c);pos+=s_c;}else{pos+=lzw_decode(buf+s_o,s_c,raw+pos,raw_size-pos);}}}
if(pos!=raw_size){fprintf(stderr,"tiff2raw: cozulen bayt uyusmuyor (%zu != %zu)\n",pos,raw_size);free(raw);free(buf);return 1;}
if(pred==2){for(uint32_t y=0;y<h;y++){uint8_t *row=raw+(size_t)y*w*spp;for(uint32_t x=spp;x<w*spp;x++)row[x]=(uint8_t)(row[x]+row[x-spp]);}}
size_t out_px=(size_t)w*(size_t)h;if(spp==3){for(size_t p=0;p<out_px;p++)raw[p]=raw[p*3];}
size_t wr=fwrite(raw,1,out_px,stdout);fflush(stdout);free(raw);free(buf);return(wr==out_px)?0:1;}
