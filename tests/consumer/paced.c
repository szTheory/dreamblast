/* Independent public-SDK oracle for the original compiled paced guest. Tile geometry, colours, mailbox
 * addresses and the wait window are hand-written literals here; nothing is read from the guest or its
 * fixture. The consumer keeps its own model of the 16 tile colours (undrawn tiles are zero), updates tile
 * (t - 1) mod 16 at every completed tick t from the controller word it observes at that step, and compares
 * every pixel of the 320 x 240 frame with the model. */
#include <dreamblast/dreamblast.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQUIRE(c) do { if (!(c)) { (void)fprintf(stderr,"semantic_mismatch: line %d %s\n",__LINE__,#c);return 77; } } while(0)
#define MAILBOX UINT32_C(0x8c030000)
#define WINDOW 16384U
#define TILE_COUNT 16U
#define TILE_SIZE 16U
#define ROW_Y 64U
#define ROW_X 64U
#define GREEN UINT16_C(0x07e0)
#define RED UINT16_C(0xf800)
#define STORES_PER_TICK 256U
#define PARTIAL_BUDGET 1500U
typedef struct view { uint32_t tick, sampled; uint64_t retired; } view;
static db_machine *owned_m,*owned_n;
static void *owned_ram;
static unsigned busy_run,handler_max;
static void cleanup(void) { db_destroy(owned_m);db_destroy(owned_n);free(owned_ram);owned_m=NULL;owned_n=NULL;owned_ram=NULL; }
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8U)|((uint32_t)p[2]<<16U)|((uint32_t)p[3]<<24U); }
static int same(const db_snapshot *a,const db_snapshot *b) {
    return memcmp(a->gpr,b->gpr,sizeof(a->gpr))==0 && a->pc==b->pc && a->loaded==b->loaded &&
        a->retired==b->retired && a->t==b->t && a->pending_branch==b->pending_branch && a->branch_target==b->branch_target;
}
/* Every pixel of the frame against the model: undrawn tiles and everything outside the row are zero. */
static int frame(db_machine *m,const uint16_t *tiles,int wrong) {
    uint8_t pixels[DB_FRAME_BYTES];db_framebuffer_snapshot info;
    REQUIRE(db_copy_framebuffer(m,pixels,sizeof(pixels),&info)==DB_OK && info.valid==1U && info.width==320U && info.height==240U &&
        info.stride_bytes==640U && info.format==DB_PIXEL_FORMAT_RGB565_LE && info.length_bytes==sizeof(pixels) && info.vram_offset==0U);
    for(unsigned y=0U;y<240U;++y) for(unsigned x=0U;x<320U;++x) {
        uint16_t expect=y>=ROW_Y && y<ROW_Y+TILE_SIZE && x>=ROW_X ? tiles[(x-ROW_X)/TILE_SIZE] : 0U;
        if(wrong && x==ROW_X && y==ROW_Y) expect^=1U;
        size_t offset=((size_t)y*320U+x)*2U;
        REQUIRE(((uint16_t)pixels[offset]|((uint16_t)pixels[offset+1U]<<8U))==expect);
    }
    return 0;
}
/* One instruction, then the mailbox: the length of the longest run of steps with busy set is the handler bound. */
static int step(db_machine *m,uint32_t *tick,uint32_t *sampled,uint32_t *busy) {
    db_run_result r;uint8_t box[12];
    REQUIRE(db_run(m,1U,&r)==DB_OK);
    if(r.stop!=DB_STOP_BUDGET) { (void)fprintf(stderr,"%s pc=%08lx opcode=%04x\n",r.stop==DB_STOP_UNSUPPORTED_OPCODE?"unsupported_instruction":"guest_failure",(unsigned long)r.pc,(unsigned)r.opcode);return 75; }
    REQUIRE(db_read_memory(m,MAILBOX,box,sizeof(box))==DB_OK);
    *tick=word(box);*sampled=word(box+4U);*busy=word(box+8U);
    REQUIRE(*busy<=1U);
    if(*busy==1U) { if(++busy_run>handler_max) handler_max=busy_run; } else busy_run=0U;
    return 0;
}
/* Tick t draws tile (t-1) mod 16, green when bit 2 of the sampled word is set (A released), else red. */
static int draw_model(db_machine *m,uint16_t *tiles,uint32_t tick,uint32_t sampled,view *out,int wrong) {
    db_snapshot state;
    REQUIRE(db_inspect(m,&state)==DB_OK);
    out->tick=tick;out->sampled=sampled;out->retired=state.retired;
    tiles[(tick-1U)%TILE_COUNT]=(sampled&4U)!=0U ? GREEN : RED;
    return frame(m,tiles,wrong);
}
/* Single-step until the guest has completed the next tick and is not busy; then model and compare. */
static int next_tick(db_machine *m,uint16_t *tiles,uint32_t *last,view *out,int wrong) {
    const uint32_t target=*last+1U;
    for(unsigned i=0U;i<WINDOW;++i) {
        uint32_t tick,sampled,busy;int code=step(m,&tick,&sampled,&busy);if(code) return code;
        REQUIRE(tick==target || tick==*last);
        if(busy==0U && tick==target) { code=draw_model(m,tiles,tick,sampled,out,wrong);if(code) return code;*last=target;return 0; }
    }
    (void)fprintf(stderr,"missing_output: no completed tick within %u instructions\n",WINDOW);return 74;
}
/* Submit a button state and advance until a completed tick shows it; ticks in between are modeled as observed. */
static int settle(db_machine *m,uint16_t *tiles,uint32_t *last,view *out,uint16_t buttons,int wrong) {
    const db_scene_input input={buttons,0U,0U,128U,128U};
    REQUIRE(db_submit_input(m,&input)==DB_OK);
    for(unsigned attempt=0U;attempt<3U;++attempt) {
        int code=next_tick(m,tiles,last,out,wrong);if(code) return code;
        if((out->sampled&4U)==(buttons!=0U ? 0U : 4U)) return 0;
    }
    (void)fprintf(stderr,"missing_output: input not observed in three ticks\n");return 74;
}
/* Ticks with the button state unchanged: the sampled word must keep showing it. */
static int hold(db_machine *m,uint16_t *tiles,uint32_t *last,view *out,uint32_t until,uint16_t buttons) {
    while(*last<until) {
        int code=next_tick(m,tiles,last,out,0);if(code) return code;
        REQUIRE((out->sampled&4U)==(buttons!=0U ? 0U : 4U));
    }
    return 0;
}
/* One full period single-stepped with the frame copied after every step: every source revision change happens
 * while busy is set, and exactly 16 x 16 stores change it per tick. */
static int only_in_handler(db_machine *m,uint16_t *tiles,uint32_t *last,view *out) {
    uint8_t pixels[DB_FRAME_BYTES];db_framebuffer_snapshot info;
    const uint32_t target=*last+1U;
    REQUIRE(db_copy_framebuffer(m,pixels,sizeof(pixels),&info)==DB_OK);
    uint64_t revision=info.source_revision,total=0U;unsigned changed=0U;
    for(unsigned i=0U;i<WINDOW;++i) {
        uint32_t tick,sampled,busy;int code=step(m,&tick,&sampled,&busy);if(code) return code;
        REQUIRE(db_copy_framebuffer(m,pixels,sizeof(pixels),&info)==DB_OK);
        if(info.source_revision!=revision) {
            REQUIRE(busy==1U && info.source_revision>revision);
            total+=info.source_revision-revision;++changed;revision=info.source_revision;
        }
        if(busy==0U && tick==target) {
            REQUIRE(changed==STORES_PER_TICK && total==STORES_PER_TICK);
            code=draw_model(m,tiles,tick,sampled,out,0);if(code) return code;*last=target;return 0;
        }
    }
    (void)fprintf(stderr,"missing_output: no completed tick within %u instructions\n",WINDOW);return 74;
}
int main(int argc,char **argv) {
    if(atexit(cleanup)!=0)return 74;
    if(strcmp(db_build_identity(),EXPECTED_BUILD_ID)!=0) { (void)fprintf(stderr,"Dreamblast runtime identity mismatch\n");return 73; }
    if(argc!=3 && argc!=4) return 64;
    int wrong=argc==4 && strcmp(argv[3],"wrong-pixel")==0;
    int unsupported=argc==4 && strcmp(argv[3],"unsupported")==0;
    if(argc==4 && !wrong && !unsupported) return 64;
    char *end=NULL;unsigned long length=strtoul(argv[2],&end,10);
    if(argv[2][0]<'0'||argv[2][0]>'9'||end==NULL||*end!='\0'||length==0UL||length>DB_SCENE_IMAGE_MAX||(length&1UL))return 64;
    uint8_t image[DB_SCENE_IMAGE_MAX];FILE *f=fopen(argv[1],"rb");if(f==NULL)return 74;
    size_t got=fread(image,1U,sizeof(image),f);int extra=fgetc(f),error=ferror(f),closed=fclose(f);
    REQUIRE(!error && !closed && extra==EOF && got==length);
    if(unsupported) { image[0]=255U;image[1]=255U; }
    REQUIRE(db_create(DB_SCENE_PROFILE_ID,&owned_m)==DB_OK && db_create(DB_SCENE_PROFILE_ID,&owned_n)==DB_OK);
    db_machine *m=owned_m,*n=owned_n;
    REQUIRE(db_load(m,image,got,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK && db_load(n,image,got,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK);
    uint16_t tiles[TILE_COUNT];memset(tiles,0,sizeof(tiles));
    uint32_t last=0U;view v;int code;uint32_t ticks[5];uint64_t retired[5];
    /* first tick, A released */
    code=settle(m,tiles,&last,&v,0U,wrong);if(code) return code;
    REQUIRE(last==1U && tiles[0]==GREEN);
    db_snapshot first;REQUIRE(db_inspect(m,&first)==DB_OK);
    ticks[0]=v.tick;retired[0]=v.retired;
    /* released: ticks 2 to 4 */
    code=hold(m,tiles,&last,&v,4U,0U);if(code) return code;
    ticks[1]=v.tick;retired[1]=v.retired;
    /* pressed: the next completed tick shows A pressed, then two more */
    code=settle(m,tiles,&last,&v,DB_SCENE_BUTTON_A,0);if(code) return code;
    REQUIRE(last==5U && tiles[4]==RED);
    code=hold(m,tiles,&last,&v,7U,DB_SCENE_BUTTON_A);if(code) return code;
    ticks[2]=v.tick;retired[2]=v.retired;
    /* released again, then input changed while a period is incomplete is honoured at the next completed tick */
    code=settle(m,tiles,&last,&v,0U,0);if(code) return code;
    REQUIRE(last==8U && tiles[7]==GREEN);
    db_run_result partial;uint8_t box[12];
    REQUIRE(db_run(m,PARTIAL_BUDGET,&partial)==DB_OK && partial.stop==DB_STOP_BUDGET && partial.retired==PARTIAL_BUDGET);
    REQUIRE(db_read_memory(m,MAILBOX,box,sizeof(box))==DB_OK && word(box)==last && word(box+8U)==0U);
    code=settle(m,tiles,&last,&v,DB_SCENE_BUTTON_A,0);if(code) return code;
    REQUIRE(last==9U && tiles[8]==RED);
    ticks[3]=v.tick;retired[3]=v.retired;
    /* wrap: tile 0 was drawn green at tick 1 and is redrawn red at tick 17 */
    code=hold(m,tiles,&last,&v,16U,DB_SCENE_BUTTON_A);if(code) return code;
    REQUIRE(tiles[0]==GREEN);
    code=hold(m,tiles,&last,&v,17U,DB_SCENE_BUTTON_A);if(code) return code;
    REQUIRE(tiles[0]==RED);
    ticks[4]=v.tick;retired[4]=v.retired;
    /* pixels change only inside the handler: one more full period, stepped with the frame copied each step */
    code=only_in_handler(m,tiles,&last,&v);if(code) return code;
    REQUIRE(last==18U);
    /* isolation: a second machine advanced with A pressed shows a red tile 0; the first is untouched */
    db_snapshot before_other,after_other;REQUIRE(db_inspect(m,&before_other)==DB_OK);
    const db_scene_input pressed={DB_SCENE_BUTTON_A,0U,0U,128U,128U};
    uint16_t other_tiles[TILE_COUNT];memset(other_tiles,0,sizeof(other_tiles));uint32_t other_last=0U;view other;
    REQUIRE(db_submit_input(n,&pressed)==DB_OK);
    code=next_tick(n,other_tiles,&other_last,&other,0);if(code) return code;
    REQUIRE(other.tick==1U && (other.sampled&4U)==0U && other_tiles[0]==RED && tiles[0]==RED);
    REQUIRE(db_inspect(m,&after_other)==DB_OK && same(&before_other,&after_other) && frame(m,tiles,0)==0);
    /* reset replay: the same first tick, snapshot and frame */
    REQUIRE(db_reset(m)==DB_OK);
    memset(tiles,0,sizeof(tiles));last=0U;
    code=settle(m,tiles,&last,&v,0U,0);if(code) return code;
    db_snapshot replay;REQUIRE(db_inspect(m,&replay)==DB_OK);
    REQUIRE(last==1U && tiles[0]==GREEN && same(&first,&replay));
    /* refused loads leave the instance unchanged and a valid load reproduces the first tick */
    uint8_t *ram=malloc(DB_SCENE_RAM_SIZE);owned_ram=ram;REQUIRE(ram!=NULL);
    REQUIRE(db_read_memory(m,DB_SCENE_RAM_BASE,ram,DB_SCENE_RAM_SIZE)==DB_OK);
    db_snapshot before,after;REQUIRE(db_inspect(m,&before)==DB_OK);
    REQUIRE(db_load(m,image,got,DB_SCENE_ENTRY+1U,DB_SCENE_ENTRY)!=DB_OK);
    REQUIRE(db_load(m,image,got,DB_SCENE_RAM_BASE+DB_SCENE_RAM_SIZE-2U,DB_SCENE_RAM_BASE+DB_SCENE_RAM_SIZE-2U)!=DB_OK);
    REQUIRE(db_inspect(m,&after)==DB_OK && same(&before,&after));
    uint8_t piece[4096];for(uint32_t offset=0U;offset<DB_SCENE_RAM_SIZE;offset+=(uint32_t)sizeof(piece)) {
        REQUIRE(db_read_memory(m,DB_SCENE_RAM_BASE+offset,piece,sizeof(piece))==DB_OK && memcmp(piece,ram+offset,sizeof(piece))==0);
    }
    free(ram);owned_ram=NULL;REQUIRE(frame(m,tiles,0)==0);
    REQUIRE(db_load(m,image,got,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK);
    memset(tiles,0,sizeof(tiles));last=0U;
    code=settle(m,tiles,&last,&v,0U,0);if(code) return code;
    REQUIRE(db_inspect(m,&after)==DB_OK && last==1U && tiles[0]==GREEN && same(&first,&after));
    /* canaries: refused calls leave caller storage untouched */
    db_run_result output,expected;memset(&output,0xa5,sizeof(output));expected=output;
    REQUIRE(db_run(m,DB_MAX_BUDGET+1U,&output)==DB_LIMIT_EXCEEDED && memcmp(&output,&expected,sizeof(output))==0);
    uint8_t canary=0xa5U;db_framebuffer_snapshot metadata,expected_metadata;
    memset(&metadata,0xa5,sizeof(metadata));expected_metadata=metadata;
    REQUIRE(db_copy_framebuffer(m,&canary,1U,&metadata)==DB_RESOURCE_EXHAUSTED && canary==0xa5U && memcmp(&metadata,&expected_metadata,sizeof(metadata))==0);
    cleanup();
    (void)printf("{\"schema\":1,\"status\":\"passed\",\"image_bytes\":%lu,\"core_identity\":\"%s\",\"observations\":[\"first_tick\",\"released\",\"pressed\",\"mid_period\",\"wrap\",\"only_in_handler\",\"reset_replay\",\"isolation\",\"refused_load\",\"canaries\"],\"ticks\":[%lu,%lu,%lu,%lu,%lu],\"retired\":[%llu,%llu,%llu,%llu,%llu],\"handler_max\":%u}\n",
        length,EXPECTED_BUILD_ID,(unsigned long)ticks[0],(unsigned long)ticks[1],(unsigned long)ticks[2],(unsigned long)ticks[3],(unsigned long)ticks[4],
        (unsigned long long)retired[0],(unsigned long long)retired[1],(unsigned long long)retired[2],(unsigned long long)retired[3],(unsigned long long)retired[4],handler_max);
    return 0;
}
