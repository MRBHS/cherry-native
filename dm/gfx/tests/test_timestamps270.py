"""270: production query ownership, carry assembly and slot-fence guards, mocked Vulkan only."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[3];v=r/'dm/gfx/vk_android';s=(v/'vka_exec.c').read_text()
carry=s[s.index('typedef struct { uint64_t fence; pop *ops; int n; } carry_t;'):s.index('static uint64_t sub_commit(',s.index('static pop *carry_take'))]
slot=s[s.index('static int slot_ready('):s.index('void vka_rp_sub_begin',s.index('static int slot_ready('))]
release=s[s.index('static void drop_reports('):s.index('static int seg_ts',s.index('static void drop_reports('))]
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
static int oom, allocations, releases;
static void *alloc268(size_t n,size_t z){if(oom)return NULL;void *p=calloc(n,z);if(p)allocations++;return p;}
static void free268(void *p){if(p)releases++;free(p);}
#define calloc alloc268
#define free free268
#include "vka_timestamps268.h"
#undef calloc
#undef free
#define VRED_ONCE(...) ((void)0)
static int oom_malloc;
static void *malloc271(size_t z){return oom_malloc?NULL:malloc(z);}
#define malloc malloc271
typedef struct {int kind;uint32_t mode,v,type;uint64_t addr,q0,q1;} pop;
static int legacy;
static int history268(void){return !legacy;}
'''+release+'\n'+carry+r'''
static int wait_result,reset_result,hung,wait_calls,reset_calls,done_calls,failed,timeline_ok;
typedef int VkResult;
#define VK_SUCCESS 0
#define VK_TRUE 1
#define VK_TIMEOUT 2
static struct {int cb;uint64_t fence;int vf,vf_on;} g_slot[8];
static unsigned char g_slot_ts[8];
static struct {int dev;} V;
static uint64_t vka_hang_ns(void){return 100;}
static int vka_hung(void){return hung;}
static int vka_wait_done(uint64_t f,uint64_t t){(void)f;(void)t;return timeline_ok;}
static void vka_slot_failed(uint64_t f,int r){(void)f;(void)r;failed++;hung=1;}
static void gpu_slot_done(unsigned k){(void)k;done_calls++;}
static int fake_wait(int d,int n,int *f,int all,uint64_t t){(void)d;(void)n;(void)f;(void)all;(void)t;wait_calls++;return wait_result;}
static int fake_reset(int d,int n,int *f){(void)d;(void)n;(void)f;reset_calls++;return reset_result;}
static struct {int(*vkWaitForFences)(int,int,int*,int,uint64_t);int(*vkResetFences)(int,int,int*);} vk={fake_wait,fake_reset};
'''+slot+r'''
typedef struct {uint64_t frame;int ready,calls;} fetch_ctx;
static int fetch(void *c,unsigned slot,unsigned i,uint64_t *t){fetch_ctx *x=c;(void)slot;x->calls++;if(!x->ready)return 0;*t=x->frame*1000+i;return 1;}
static void *reader(void *ptr){ts268_batch *b=ptr;for(int i=0;i<1000;i++){uint64_t t;assert(ts268_get(b,0,&t)&&t==0);}ts268_release(b);return NULL;}
int main(void){
 oom=1;assert(!ts268_new(0));oom=0;ts268_release(NULL);
 ts268_batch *b=ts268_new(0);assert(b);ts268_count(b,2);uint64_t t=99;fetch_ctx c={0,1,0};assert(!ts268_get(b,0,&t)&&t==99&&c.calls==0);
 ts268_seal(b,fetch,&c);assert(ts268_get(b,0,&t)&&t==0);assert(ts268_get(b,1,&t)&&t==1);assert(!ts268_get(b,2,&t));assert(c.calls==2);c.frame=9;ts268_seal(b,fetch,&c);assert(c.calls==2);ts268_count(b,128);assert(b->count==2);
 pthread_t readers[8];for(int i=0;i<8;i++){ts268_hold(b);assert(!pthread_create(&readers[i],NULL,reader,b));}for(int i=0;i<8;i++)pthread_join(readers[i],NULL);ts268_release(b);
 b=ts268_new(0);ts268_count(b,1);c=(fetch_ctx){0,0,0};ts268_seal(b,fetch,&c);assert(!ts268_get(b,0,&t));ts268_release(b);
 // Sixty old uses retain three reports each: more than128 total; no bounded history eviction.
 for(int i=0;i<60;i++){
  b=ts268_new(i%8);ts268_count(b,3);c=(fetch_ctx){(uint64_t)i,1,0};ts268_seal(b,fetch,&c);
  pop *ops=calloc(3,sizeof *ops);for(int j=0;j<3;j++){ts268_hold(b);ops[j]=(pop){.kind=2,.v=(unsigned)(i%8*128+j+1),.q0=(uint64_t)(uintptr_t)b};}
  int n=3;assert(!carry_take(i+1,0,ops,&n)&&n==0);ts268_release(b);
 }
 int n=0;pop *all=carry_take(61,61,NULL,&n);assert(n==180&&g_ncarry==0);
 for(int i=0;i<n;i++){b=(ts268_batch *)(uintptr_t)all[i].q0;assert(ts268_get(b,(all[i].v-1)%128,&t));assert(t==(uint64_t)(i/3)*1000+i%3);}
 drop_reports(all,n);
 // 271: a signalled commit with nothing posted (ops NULL) and no carry returns NULL untouched; with a carry it joins only the carried ops.
 n=0;assert(!carry_take(70,70,NULL,&n)&&n==0);
 {pop *one=calloc(1,sizeof *one);one[0]=(pop){.kind=1};n=1;assert(!carry_take(71,0,one,&n)&&n==0&&g_ncarry==1);n=0;all=carry_take(72,72,NULL,&n);assert(all&&n==1&&all[0].kind==1&&g_ncarry==0);free(all);}
 // 271: out of memory while joining drops the carried and the new reports, frees their batches, and returns nothing.
 {b=ts268_new(0);ts268_count(b,1);c=(fetch_ctx){0,1,0};ts268_seal(b,fetch,&c);pop *x=calloc(1,sizeof *x),*y=calloc(1,sizeof *y);ts268_hold(b);ts268_hold(b);x[0]=(pop){.kind=2,.v=1,.q0=(uint64_t)(uintptr_t)b};y[0]=x[0];ts268_release(b);
  n=1;assert(!carry_take(80,0,x,&n));n=1;oom_malloc=1;assert(!carry_take(81,81,y,&n)&&n==0&&g_ncarry==0);oom_malloc=0;}
 // No reset or query read after an incomplete fence, timeout or device loss.
 for(int err=1;err<=3;err++){hung=failed=reset_calls=done_calls=0;wait_result=err==1?2:err==2?-4:0;reset_result=err==3?-1:0;g_slot[0].vf_on=1;g_slot_ts[0]=1;assert(!slot_ready(0));assert(failed==1&&g_slot[0].vf_on);assert(!done_calls);assert(reset_calls==(err==3));}
 hung=failed=reset_calls=done_calls=0;wait_result=reset_result=0;assert(slot_ready(0));assert(!g_slot[0].vf_on&&reset_calls==1&&done_calls==1);
 g_slot[0].fence=1;timeline_ok=0;assert(!slot_ready(0));hung=0;timeline_ok=1;assert(slot_ready(0));hung=1;assert(!slot_ready(0));
 assert(allocations==releases);printf("270 query snapshots/carry/fence guards PASS: valid zero vs unavailable,180reports/60generations,8readers,OOM,timeout/device-loss/reset-failure; all%d batches freed\n",allocations);
}
'''
with tempfile.TemporaryDirectory() as td:
 p=Path(td);(p/'test.c').write_text(code);subprocess.run(['cc','-std=c11','-g','-O1','-pthread','-fsanitize=address,undefined','-I',str(v),str(p/'test.c'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True,timeout=30)
