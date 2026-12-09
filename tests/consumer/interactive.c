/* Independent public-SDK lifecycle oracle for original compiled C. */
#include <dreamblast/dreamblast.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQUIRE(c) do { if (!(c)) { (void)fprintf(stderr,"semantic_mismatch: line %d %s\n",__LINE__,#c);return 77; } } while(0)
typedef struct trace { db_snapshot state; uint32_t poll; } trace;
static db_machine *owned_m,*owned_n;
static void *owned_ram;
static void cleanup(void) { db_destroy(owned_m);db_destroy(owned_n);free(owned_ram);owned_m=NULL;owned_n=NULL;owned_ram=NULL; }
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8U)|((uint32_t)p[2]<<16U)|((uint32_t)p[3]<<24U); }
static int same(const db_snapshot *a,const db_snapshot *b) {
    return memcmp(a->gpr,b->gpr,sizeof(a->gpr))==0 && a->pc==b->pc && a->loaded==b->loaded &&
        a->retired==b->retired && a->t==b->t && a->pending_branch==b->pending_branch && a->branch_target==b->branch_target;
}
static int frame(db_machine *m,uint16_t pressed,int wrong) {
    uint8_t pixels[DB_FRAME_BYTES];db_framebuffer_snapshot info;
    REQUIRE(db_copy_framebuffer(m,pixels,sizeof(pixels),&info)==DB_OK && info.valid==1U && info.width==320U && info.height==240U &&
        info.stride_bytes==640U && info.format==DB_PIXEL_FORMAT_RGB565_LE && info.length_bytes==sizeof(pixels) && info.vram_offset==0U);
    for(unsigned y=0U;y<240U;++y) for(unsigned x=0U;x<320U;++x) {
        uint16_t expect=x>=64U && x<80U && y>=64U && y<80U ? (pressed ? UINT16_C(0xf800):UINT16_C(0x07e0)) : 0U;
        if(wrong && x==64U && y==64U) expect^=1U;
        size_t offset=((size_t)y*320U+x)*2U;
        REQUIRE(((uint16_t)pixels[offset]|((uint16_t)pixels[offset+1U]<<8U))==expect);
    }
    return 0;
}
static int advance(db_machine *m,uint16_t pressed,uint32_t previous,trace *out,int wrong) {
    const db_scene_input input={pressed,0U,0U,128U,128U};
    REQUIRE(db_submit_input(m,&input)==DB_OK);
    for(unsigned i=0U;i<16384U;++i) {
        db_run_result r;uint8_t checkpoint[12];
        REQUIRE(db_run(m,1U,&r)==DB_OK);
        if(r.stop!=DB_STOP_BUDGET) { (void)fprintf(stderr,"%s pc=%08lx opcode=%04x\n",r.stop==DB_STOP_UNSUPPORTED_OPCODE?"unsupported_instruction":"guest_failure",(unsigned long)r.pc,(unsigned)r.opcode);return 75; }
        REQUIRE(db_read_memory(m,UINT32_C(0x8c030000),checkpoint,sizeof(checkpoint))==DB_OK);
        const uint32_t poll=word(checkpoint),sampled=word(checkpoint+4U),busy=word(checkpoint+8U);
        if(busy==0U && poll>previous && (sampled&4U)==(pressed?0U:4U)) {
            int status=frame(m,pressed,wrong);if(status) return status;
            REQUIRE(db_inspect(m,&out->state)==DB_OK);out->poll=poll;return 0;
        }
    }
    (void)fprintf(stderr,"missing_output: newer completed matching poll\n");return 74;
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
    trace neutral,pressed,released,reset,other,continued;int code;
    code=advance(m,0U,0U,&neutral,wrong);if(code)return code;
    /* Input is deliberately changed while the next iteration is incomplete. */
    db_run_result partial;REQUIRE(db_run(m,8U,&partial)==DB_OK && partial.stop==DB_STOP_BUDGET);
    code=advance(m,DB_SCENE_BUTTON_A,neutral.poll,&pressed,0);if(code)return code;
    code=advance(m,0U,pressed.poll,&released,0);if(code)return code;
    code=advance(n,DB_SCENE_BUTTON_A,0U,&other,0);if(code)return code;
    db_snapshot isolated;REQUIRE(db_inspect(n,&isolated)==DB_OK);
    code=advance(m,DB_SCENE_BUTTON_A,released.poll,&continued,0);if(code)return code;
    db_snapshot isolated_after;REQUIRE(db_inspect(n,&isolated_after)==DB_OK && same(&isolated,&isolated_after));
    REQUIRE(frame(n,DB_SCENE_BUTTON_A,0)==0 && other.poll==1U);
    REQUIRE(db_reset(m)==DB_OK);
    code=advance(m,0U,0U,&reset,0);if(code)return code;
    REQUIRE(reset.poll==neutral.poll && same(&reset.state,&neutral.state));
    uint8_t *ram=malloc(DB_SCENE_RAM_SIZE);owned_ram=ram;REQUIRE(ram!=NULL);
    REQUIRE(db_read_memory(m,DB_SCENE_RAM_BASE,ram,DB_SCENE_RAM_SIZE)==DB_OK);
    db_snapshot before,after;REQUIRE(db_inspect(m,&before)==DB_OK);
    REQUIRE(db_load(m,image,got,DB_SCENE_ENTRY+1U,DB_SCENE_ENTRY)!=DB_OK);
    REQUIRE(db_load(m,image,got,DB_SCENE_RAM_BASE+DB_SCENE_RAM_SIZE-2U,DB_SCENE_RAM_BASE+DB_SCENE_RAM_SIZE-2U)!=DB_OK);
    REQUIRE(db_inspect(m,&after)==DB_OK && same(&before,&after));
    uint8_t piece[4096];for(uint32_t offset=0U;offset<DB_SCENE_RAM_SIZE;offset+=(uint32_t)sizeof(piece)) {
        REQUIRE(db_read_memory(m,DB_SCENE_RAM_BASE+offset,piece,sizeof(piece))==DB_OK && memcmp(piece,ram+offset,sizeof(piece))==0);
    }
    free(ram);owned_ram=NULL;REQUIRE(frame(m,0U,0)==0);
    db_run_result output,expected;memset(&output,0xa5,sizeof(output));expected=output;
    REQUIRE(db_run(m,DB_MAX_BUDGET+1U,&output)==DB_LIMIT_EXCEEDED && memcmp(&output,&expected,sizeof(output))==0);
    uint8_t canary=0xa5U;db_framebuffer_snapshot metadata,expected_metadata;
    memset(&metadata,0xa5,sizeof(metadata));expected_metadata=metadata;
    REQUIRE(db_copy_framebuffer(m,&canary,1U,&metadata)==DB_RESOURCE_EXHAUSTED && canary==0xa5U && memcmp(&metadata,&expected_metadata,sizeof(metadata))==0);
    code=advance(m,DB_SCENE_BUTTON_A,reset.poll,&continued,0);if(code)return code;
    cleanup();
    (void)printf("{\"schema\":1,\"status\":\"passed\",\"image_bytes\":%lu,\"core_identity\":\"%s\",\"observations\":[\"neutral\",\"pressed\",\"released\",\"reset_replay\",\"isolation\",\"refused_load\",\"canaries\",\"mid_iteration\"],\"polls\":[%lu,%lu,%lu],\"retired\":[%llu,%llu,%llu]}\n",length,EXPECTED_BUILD_ID,(unsigned long)neutral.poll,(unsigned long)pressed.poll,(unsigned long)released.poll,(unsigned long long)neutral.state.retired,(unsigned long long)pressed.state.retired,(unsigned long long)released.state.retired);
    return 0;
}
