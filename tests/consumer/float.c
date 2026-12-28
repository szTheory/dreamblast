/* Independent public-SDK oracle for the original compiled single-precision guest. The result addresses, the expected
 * float bit patterns (round to nearest and round toward zero), the four tile colours and geometry, the completion word
 * and the retired-instruction bound are hand-written literals here, taken from the reviewed model output; nothing is
 * read from the guest, its fixture or the Core. Results are read with db_read_memory and every pixel of the 320 x 240
 * frame is compared with the model of the four tiles (everything else is zero).
 * Optional fourth argument: wrong-ulp (one expected bit pattern off by one in its last bit) or wrong-rounding (the
 * first step whose two modes differ expects the other mode's value); both must exit 77 with semantic_mismatch.
 * diagnostic-load (the admitted image into the diagnostic profile: exit 76 profile_refused) and diagnostic-float (an eight byte
 * probe image whose first word is a float form: retires in the scene profile, unsupported in the diagnostic profile: exit 75).
 * Determinism modes split, reset and two-instance first run the guest one retired instruction at a time and check that
 * baseline (the snapshot, the completion and result region, the whole frame) against the literals above; every later run is
 * compared with the baseline at exactly the same retired count and must also equal the literals. */
#include <dreamblast/dreamblast.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQUIRE(c) do { if (!(c)) { (void)fprintf(stderr,"semantic_mismatch: line %d %s\n",__LINE__,#c);return 77; } } while(0)
#define COMPLETION UINT32_C(0x8c030000)
#define COMPLETION_VALUE UINT32_C(0xc0170001)
#define RESULT_BASE UINT32_C(0x8c030010)
#define RESULT_COUNT 21U
#define BOUND 16384U
#define TILE_COUNT 4U
#define TILE_SIZE 16U
#define DREQUIRE(c,what) do { if (!(c)) { (void)fprintf(stderr,"semantic_mismatch: %s mode=%s\n",what,mode_name);return 77; } } while(0)
#define REGION_BYTES (0x10U+RESULT_COUNT*4U)
#define STATUS_LOAD_MASK UINT16_C(0xf0ff)
#define STATUS_LOAD_MATCH UINT16_C(0x406a)
#define SPLIT_DENSE 48U
#define SPLIT_STRIDE 37U
#define SLICE_ONE 17U
#define SLICE_TWO 5U
#define STATUS_LOADS 3U /* the guest loads the status register exactly three times (round to nearest, toward zero, nearest) */
#define EXPECTED_RETIRED 4710U /* retired instructions from reset to the completion word, counted by the reviewed baseline */
#define PROBE_BYTES 8UL
static db_machine *owned_m,*owned_second;
static const char *mode_name="positive";
static void cleanup(void) { db_destroy(owned_m);owned_m=NULL;db_destroy(owned_second);owned_second=NULL; }
static uint32_t word(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8U)|((uint32_t)p[2]<<16U)|((uint32_t)p[3]<<24U); }
/* Stored order (21 words from RESULT_BASE): round to nearest, then round toward zero, then round to nearest again. */
static const uint32_t RESULTS[RESULT_COUNT]={
    /* round to nearest */
    UINT32_C(0x3fdc167f), /* 0 add */
    UINT32_C(0x3fdc167d), /* 1 subtract */
    UINT32_C(0x4018abcf), /* 2 multiply */
    /* round toward zero */
    UINT32_C(0x3fdc167e), /* 3 add */
    UINT32_C(0x3fdc167d), /* 4 subtract */
    UINT32_C(0x4018abce), /* 5 multiply */
    UINT32_C(0x3fa38511), /* 6 divide */
    UINT32_C(0x3f9dd30a), /* 7 square root */
    UINT32_C(0x3e26f864), /* 8 fused multiply-add */
    UINT32_C(0x4b800001), /* 9 convert from integer */
    UINT32_C(0xbdaebcc0), /* 10 multiply then add, two roundings */
    /* round to nearest again */
    UINT32_C(0x3fa38512), /* 11 divide */
    UINT32_C(0x3f9dd30b), /* 12 square root */
    UINT32_C(0x3e26f865), /* 13 fused multiply-add */
    UINT32_C(0x4b800002), /* 14 convert from integer */
    UINT32_C(0xbdaebca0), /* 15 multiply then add, two roundings */
    UINT32_C(0xfffff09f), /* 16 truncate to integer */
    UINT32_C(0xc000ead7), /* 17 negate */
    UINT32_C(0x412b11e5), /* 18 absolute value */
    UINT32_C(0x00000035), /* 19 compare bits */
    UINT32_C(0x3fb4a5f3)  /* 20 load then store through the transfer register */
};
/* Tile colours left to right: nearest add, nearest multiply, toward-zero add, toward-zero multiply. */
static const uint16_t TILES[TILE_COUNT]={UINT16_C(0x167f),UINT16_C(0xabcf),UINT16_C(0x167e),UINT16_C(0xabce)};
static int check_pixels(const uint8_t *pixels) {
    for(unsigned y=0U;y<240U;++y) for(unsigned x=0U;x<320U;++x) {
        uint16_t expect=y<TILE_SIZE && x<TILE_SIZE*TILE_COUNT ? TILES[x/TILE_SIZE] : 0U;
        size_t offset=((size_t)y*320U+x)*2U;
        REQUIRE(((uint16_t)pixels[offset]|((uint16_t)pixels[offset+1U]<<8U))==expect);
    }
    return 0;
}
static int copy_frame(db_machine *m,uint8_t *pixels) {
    db_framebuffer_snapshot info;
    REQUIRE(db_copy_framebuffer(m,pixels,DB_FRAME_BYTES,&info)==DB_OK && info.valid==1U && info.width==320U && info.height==240U &&
        info.stride_bytes==640U && info.format==DB_PIXEL_FORMAT_RGB565_LE && info.length_bytes==DB_FRAME_BYTES && info.vram_offset==0U);
    return 0;
}
static int frame(db_machine *m) {
    static uint8_t pixels[DB_FRAME_BYTES];
    if(copy_frame(m,pixels)!=0)return 77;
    return check_pixels(pixels);
}
/* One observation: the snapshot, the completion word and result region, and the whole frame. */
typedef struct observation { db_snapshot state; uint8_t region[REGION_BYTES]; uint8_t pixels[DB_FRAME_BYTES]; } observation;
static observation baseline_obs,seen_obs,second_obs;
static uint32_t retired_total;
static uint32_t status_loads[STATUS_LOADS],status_pcs[STATUS_LOADS];
static unsigned status_load_count;
static int observe_machine(db_machine *m,observation *o) {
    memset(o,0,sizeof(*o));
    DREQUIRE(db_inspect(m,&o->state)==DB_OK,"snapshot unavailable");
    DREQUIRE(db_read_memory(m,COMPLETION,o->region,sizeof(o->region))==DB_OK,"result region unreadable");
    return 0;
}
static int observe(db_machine *m,observation *o) {
    if(observe_machine(m,o)!=0)return 77;
    return copy_frame(m,o->pixels)==0 ? 0 : 77;
}
/* The observation equals the hard-coded literals: completion word, 21 result words and the model of the four tiles. */
static int against_literals(const observation *o,const char *what) {
    DREQUIRE(word(o->region)==COMPLETION_VALUE,what);
    for(unsigned i=0U;i<RESULT_COUNT;++i) DREQUIRE(word(o->region+0x10U+4U*i)==RESULTS[i],what);
    return check_pixels(o->pixels);
}
/* Field by field: the padding of a snapshot copied as a whole is unspecified, so it is never compared. */
static int snapshot_equal(const db_snapshot *a,const db_snapshot *b) {
    for(unsigned i=0U;i<16U;++i) if(a->gpr[i]!=b->gpr[i])return 0;
    return a->pc==b->pc && a->loaded==b->loaded && a->retired==b->retired && a->pending_branch==b->pending_branch &&
        a->branch_target==b->branch_target && a->t==b->t;
}
static int same_observation(const observation *a,const observation *b,const char *what) {
    DREQUIRE(snapshot_equal(&a->state,&b->state),what);
    DREQUIRE(memcmp(a->region,b->region,sizeof(a->region))==0,what);
    DREQUIRE(memcmp(a->pixels,b->pixels,sizeof(a->pixels))==0,what);
    return 0;
}
/* Exact budget: a stop other than the budget, or a different retired count, is a mismatch. */
static int run_exact(db_machine *m,uint32_t budget,uint64_t before,const char *what) {
    db_run_result r;
    DREQUIRE(db_run(m,budget,&r)==DB_OK && r.stop==DB_STOP_BUDGET && r.retired==budget && r.cumulative_retired==before+budget,what);
    return 0;
}
static int load_machine(db_machine **slot,const uint8_t *image,size_t length) {
    DREQUIRE(db_create(DB_SCENE_PROFILE_ID,slot)==DB_OK,"create failed");
    DREQUIRE(db_load(*slot,image,length,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK,"load failed");
    return 0;
}
/* Baseline: one retired instruction at a time until the completion word shows. The retired count where it first shows is
 * retired_total. Every status register load is noted by reading its word at the program counter before the step (the opcode
 * field of a run result is set only on a fault stop). */
static int make_baseline(db_machine *m) {
    uint8_t box[4];int done=0;
    for(uint32_t i=0U;i<BOUND && !done;++i) {
        db_snapshot at;uint8_t op[2];
        DREQUIRE(db_inspect(m,&at)==DB_OK && db_read_memory(m,at.pc,op,sizeof(op))==DB_OK,"baseline instruction word");
        if(run_exact(m,1U,i,"baseline step")!=0)return 77;
        if((((uint16_t)op[0]|((uint16_t)op[1]<<8U))&STATUS_LOAD_MASK)==STATUS_LOAD_MATCH) {
            DREQUIRE(status_load_count<STATUS_LOADS,"more status register loads than the guest has");
            DREQUIRE(status_load_count==0U || (at.pc>status_pcs[status_load_count-1U] && i+1U>status_loads[status_load_count-1U]),"status register loads are not distinct and ascending");
            status_pcs[status_load_count]=at.pc;
            status_loads[status_load_count++]=i+1U;
        }
        DREQUIRE(db_read_memory(m,COMPLETION,box,sizeof(box))==DB_OK,"completion unreadable");
        if(word(box)==COMPLETION_VALUE){retired_total=i+1U;done=1;}
    }
    DREQUIRE(done,"no completion word within the bound");
    if(observe(m,&baseline_obs)!=0)return 77;
    DREQUIRE(baseline_obs.state.retired==retired_total,"baseline retired count");
    DREQUIRE(status_load_count==STATUS_LOADS,"status register loads seen differ from the guest's three");
    DREQUIRE(retired_total==EXPECTED_RETIRED,"retired count differs from the pinned count");
    return against_literals(&baseline_obs,"baseline differs from the literals");
}
static int compare_with_baseline(db_machine *m,const char *what) {
    if(observe(m,&seen_obs)!=0)return 77;
    if(against_literals(&seen_obs,what)!=0)return 77;
    return same_observation(&seen_obs,&baseline_obs,what);
}
static void mark(unsigned char *want,int64_t value) { if(value>=0 && value<=(int64_t)retired_total)want[value]=1U; }
static int split_mode(db_machine *m,unsigned *checks) {
    static unsigned char want[BOUND+1U];
    memset(want,0,sizeof(want));
    for(int64_t s=0;s<=(int64_t)SPLIT_DENSE;++s) mark(want,s);
    for(int64_t s=0;s<=(int64_t)retired_total;s+=SPLIT_STRIDE) mark(want,s);
    mark(want,(int64_t)retired_total-1);mark(want,(int64_t)retired_total);
    for(unsigned i=0U;i<status_load_count;++i) for(int64_t d=-1;d<=1;++d) mark(want,(int64_t)status_loads[i]+d);
    for(uint32_t s=0U;s<=retired_total;++s) {
        if(!want[s])continue;
        DREQUIRE(db_reset(m)==DB_OK,"reset failed");
        if(run_exact(m,s,0U,"split first part")!=0 || run_exact(m,retired_total-s,s,"split second part")!=0)return 77;
        if(compare_with_baseline(m,"split result differs from the baseline")!=0)return 77;
        ++*checks;
    }
    return 0;
}
static int reset_mode(db_machine *m,unsigned *checks) {
    db_snapshot initial;
    uint8_t zero[REGION_BYTES];
    memset(zero,0,sizeof(zero));
    DREQUIRE(db_reset(m)==DB_OK && db_inspect(m,&initial)==DB_OK,"reset failed");
    if(observe_machine(m,&seen_obs)!=0)return 77; /* no frame yet: nothing has been drawn since the reset */
    DREQUIRE(seen_obs.state.retired==0U && seen_obs.state.loaded==baseline_obs.state.loaded && seen_obs.state.pc==DB_SCENE_ENTRY,"reset did not restore the initial snapshot");
    DREQUIRE(snapshot_equal(&initial,&seen_obs.state) && memcmp(seen_obs.region,zero,sizeof(zero))==0,"reset left the completion word or results");
    ++*checks;
    if(run_exact(m,retired_total,0U,"run after reset")!=0 || compare_with_baseline(m,"run after reset differs from the baseline")!=0)return 77;
    ++*checks;
    DREQUIRE(db_reset(m)==DB_OK,"reset failed");
    if(run_exact(m,retired_total/2U,0U,"half run")!=0)return 77;
    DREQUIRE(db_reset(m)==DB_OK,"reset failed");
    if(run_exact(m,retired_total,0U,"run after reset in the middle")!=0 || compare_with_baseline(m,"run after reset in the middle differs from the baseline")!=0)return 77;
    ++*checks;
    return 0;
}
static int two_instance_mode(db_machine *m,const uint8_t *image,size_t length,unsigned *checks) {
    uint32_t done_one=0U,done_two=0U;
    DREQUIRE(db_reset(m)==DB_OK,"reset failed");
    if(run_exact(m,retired_total/2U,0U,"first instance head start")!=0)return 77;
    done_one=retired_total/2U;
    if(load_machine(&owned_second,image,length)!=0)return 77;
    while(done_one<retired_total || done_two<retired_total) {
        if(done_one<retired_total) {
            uint32_t slice=retired_total-done_one<SLICE_ONE ? retired_total-done_one : SLICE_ONE;
            if(run_exact(m,slice,done_one,"first instance slice")!=0)return 77;
            done_one+=slice;
        }
        if(done_two<retired_total) {
            uint32_t slice=retired_total-done_two<SLICE_TWO ? retired_total-done_two : SLICE_TWO;
            if(run_exact(owned_second,slice,done_two,"second instance slice")!=0)return 77;
            done_two+=slice;
        }
    }
    if(compare_with_baseline(m,"first instance differs from the baseline")!=0)return 77;
    ++*checks;
    if(observe(owned_second,&second_obs)!=0 || against_literals(&second_obs,"second instance differs from the literals")!=0 ||
        same_observation(&second_obs,&baseline_obs,"second instance differs from the baseline")!=0)return 77;
    ++*checks;
    if(same_observation(&seen_obs,&second_obs,"the two instances differ")!=0)return 77;
    ++*checks;
    return 0;
}
static int determinism(db_machine *m,const uint8_t *image,size_t length,const char *mode,unsigned long image_bytes) {
    unsigned checks=0U;
    int code;
    mode_name=mode;
    if(make_baseline(m)!=0)return 77;
    if(strcmp(mode,"split")==0) code=split_mode(m,&checks);
    else if(strcmp(mode,"reset")==0) code=reset_mode(m,&checks);
    else code=two_instance_mode(m,image,length,&checks);
    if(code!=0)return code;
    (void)printf("{\"schema\":1,\"status\":\"passed\",\"mode\":\"%s\",\"image_bytes\":%lu,\"core_identity\":\"%s\",\"observations\":[\"determinism_%s\"],\"checks\":%u}\n",
        mode,image_bytes,EXPECTED_BUILD_ID,strcmp(mode,"two-instance")==0 ? "two_instance" : mode,checks);
    return 0;
}
/* diagnostic-load: the admitted image into the diagnostic profile (256 bytes of RAM); the load must be refused (exit 76). */
static int diagnostic_load(const uint8_t *image,size_t length) {
    db_status status;
    REQUIRE(db_create(DB_PROFILE_ID,&owned_m)==DB_OK);
    status=db_load(owned_m,image,length,DB_RAM_BASE,DB_RAM_BASE);
    if(status==DB_OK) { (void)fprintf(stderr,"harness_error: the diagnostic profile accepted the image\n");return 78; }
    (void)fprintf(stderr,"profile_refused: db_load status=%d image_bytes=%lu\n",(int)status,(unsigned long)length);
    return 76;
}
/* diagnostic-float: a probe image whose first word is a float form. The scene profile retires it; the diagnostic profile
 * stops on it as an unsupported opcode with nothing retired (exit 75); any other result is a mismatch (exit 77). */
static int diagnostic_float(const uint8_t *image,size_t length) {
    db_run_result r;
    REQUIRE(length==PROBE_BYTES);
    REQUIRE(db_create(DB_SCENE_PROFILE_ID,&owned_m)==DB_OK && db_load(owned_m,image,length,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK);
    REQUIRE(db_run(owned_m,1U,&r)==DB_OK && r.stop==DB_STOP_BUDGET && r.retired==1U);
    cleanup();
    REQUIRE(db_create(DB_PROFILE_ID,&owned_m)==DB_OK && db_load(owned_m,image,length,DB_RAM_BASE,DB_RAM_BASE)==DB_OK);
    REQUIRE(db_run(owned_m,1U,&r)==DB_OK);
    REQUIRE(r.stop==DB_STOP_UNSUPPORTED_OPCODE && r.retired==0U);
    (void)fprintf(stderr,"unsupported_instruction pc=%08lx opcode=%04x\n",(unsigned long)r.pc,(unsigned)r.opcode);
    return 75;
}
int main(int argc,char **argv) {
    if(atexit(cleanup)!=0)return 74;
    if(strcmp(db_build_identity(),EXPECTED_BUILD_ID)!=0) { (void)fprintf(stderr,"Dreamblast runtime identity mismatch\n");return 73; }
    if(argc!=3 && argc!=4) return 64;
    int ulp=argc==4 && strcmp(argv[3],"wrong-ulp")==0;
    int rounding=argc==4 && strcmp(argv[3],"wrong-rounding")==0;
    int steady=argc==4 && (strcmp(argv[3],"split")==0 || strcmp(argv[3],"reset")==0 || strcmp(argv[3],"two-instance")==0);
    int diag_load=argc==4 && strcmp(argv[3],"diagnostic-load")==0;
    int diag_float=argc==4 && strcmp(argv[3],"diagnostic-float")==0;
    if(argc==4 && !ulp && !rounding && !steady && !diag_load && !diag_float) return 64;
    char *end=NULL;unsigned long length=strtoul(argv[2],&end,10);
    if(argv[2][0]<'0'||argv[2][0]>'9'||end==NULL||*end!='\0'||length==0UL||length>DB_SCENE_IMAGE_MAX||(length&1UL))return 64;
    uint8_t image[DB_SCENE_IMAGE_MAX];FILE *f=freopen(argv[1],"rb",stdin);if(f==NULL)return 74;
    size_t got=fread(image,1U,sizeof(image),f);int extra=fgetc(f),error=ferror(f);
    REQUIRE(!error && extra==EOF && got==length);
    if(diag_load || diag_float) { int code=diag_load ? diagnostic_load(image,got) : diagnostic_float(image,got);cleanup();return code; }
    uint32_t expected[RESULT_COUNT];memcpy(expected,RESULTS,sizeof(expected));
    if(ulp) expected[1]^=1U;
    if(rounding) expected[0]=UINT32_C(0x3fdc167e); /* the toward-zero add value where round to nearest is correct */
    REQUIRE(db_create(DB_SCENE_PROFILE_ID,&owned_m)==DB_OK);
    db_machine *m=owned_m;
    REQUIRE(db_load(m,image,got,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK);
    if(steady) { int code=determinism(m,image,got,argv[3],length);cleanup();return code; }
    uint8_t box[4];int done=0;uint64_t retired=0U;
    for(unsigned i=0U;i<BOUND && !done;++i) {
        db_run_result r;
        REQUIRE(db_run(m,1U,&r)==DB_OK);
        if(r.stop!=DB_STOP_BUDGET) { (void)fprintf(stderr,"%s pc=%08lx opcode=%04x\n",r.stop==DB_STOP_UNSUPPORTED_OPCODE?"unsupported_instruction":"guest_failure",(unsigned long)r.pc,(unsigned)r.opcode);return 75; }
        REQUIRE(db_read_memory(m,COMPLETION,box,sizeof(box))==DB_OK);
        retired+=r.retired;
        done=word(box)==COMPLETION_VALUE;
    }
    if(!done) { (void)fprintf(stderr,"missing_output: no completion word within %u instructions\n",BOUND);return 74; }
    uint8_t stored[RESULT_COUNT*4U];
    REQUIRE(db_read_memory(m,RESULT_BASE,stored,sizeof(stored))==DB_OK);
    for(unsigned i=0U;i<RESULT_COUNT;++i) REQUIRE(word(stored+4U*i)==expected[i]);
    REQUIRE(retired==EXPECTED_RETIRED);
    REQUIRE(frame(m)==0);
    cleanup();
    (void)printf("{\"schema\":1,\"status\":\"passed\",\"image_bytes\":%lu,\"core_identity\":\"%s\",\"observations\":[\"completion\",\"float_results\",\"rounding_modes\",\"four_tiles\",\"form_results\"],\"retired\":%llu}\n",
        length,EXPECTED_BUILD_ID,(unsigned long long)retired);
    return 0;
}
