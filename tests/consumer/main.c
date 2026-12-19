#include <dreamblast/dreamblast.h>
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if(!(c)) { fprintf(stderr,"consumer contract: %s\n",#c); return 1; } } while(0)
_Static_assert(DB_API_REVISION==10U,"Expected experimental source API revision 10");
_Static_assert(DB_PIXEL_FORMAT_RGB555_LE==2 && DB_FRAME_MAX_BYTES==UINT32_C(614400),"Expected the revision 8 video symbols");
static int equal(const db_snapshot *a,const db_snapshot *b) {
    for(unsigned i=0U;i<16U;++i) if(a->gpr[i]!=b->gpr[i]) return 0;
    return a->pc==b->pc && a->loaded==b->loaded && a->retired==b->retired &&
        a->pending_branch==b->pending_branch && a->branch_target==b->branch_target;
}
static int unchanged(db_machine *m,const db_snapshot *before,const uint8_t *ram) {
    db_snapshot now; uint8_t current[DB_RAM_SIZE];
    return db_inspect(m,&now)==DB_OK && db_read_memory(m,DB_RAM_BASE,current,sizeof(current))==DB_OK &&
        equal(before,&now) && memcmp(ram,current,sizeof(current))==0;
}
static int mailbox(db_machine *m,uint8_t expected) {
    uint8_t output[4];
    return db_read_memory(m,DB_MAILBOX,output,sizeof(output))==DB_OK && output[0]==expected &&
        output[1]==0U && output[2]==0U && output[3]==0U;
}
static int journey(int destroy_a_first) {
    db_machine *a=NULL,*b=NULL; db_run_result r; db_snapshot sa,sb,copy;
    uint8_t aram[DB_RAM_SIZE],bram[DB_RAM_SIZE];
    uint8_t original[]={0x14,0xe1,0x16,0xe2,0x13,0x63,0x2c,0x33,0x32,0x20,0x09,0x00};
    uint8_t second[sizeof(original)]; memcpy(second,original,sizeof(second)); second[2]=23U;
    CHECK(db_create(DB_PROFILE_ID,&a)==DB_OK && db_create(DB_PROFILE_ID,&b)==DB_OK);
    CHECK(db_inspect(a,&sa)==DB_OK && db_read_memory(a,DB_RAM_BASE,aram,sizeof(aram))==DB_OK);
    CHECK(db_reset(NULL)==DB_INVALID_ARGUMENT && db_reset(a)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,sizeof(original),DB_RAM_BASE,DB_RAM_BASE)==DB_OK);
    CHECK(db_load(b,second,sizeof(second),DB_RAM_BASE+32U,DB_RAM_BASE+32U)==DB_OK);
    memset(original,0xff,sizeof(original)); memset(second,0xff,sizeof(second));
    CHECK(db_run(a,4U,&r)==DB_OK && r.stop==DB_STOP_BUDGET && r.retired==4U);
    CHECK(db_inspect(a,&sa)==DB_OK && sa.gpr[3]==42U && mailbox(a,0U));
    CHECK(db_read_memory(a,DB_RAM_BASE,aram,sizeof(aram))==DB_OK);
    CHECK(db_run(b,6U,&r)==DB_OK && r.retired==6U && mailbox(b,43U));
    CHECK(unchanged(a,&sa,aram));
    CHECK(db_inspect(b,&sb)==DB_OK && db_read_memory(b,DB_RAM_BASE,bram,sizeof(bram))==DB_OK);
    uint8_t output[4]; CHECK(db_read_memory(b,DB_MAILBOX,output,sizeof(output))==DB_OK);
    output[0]=99U; copy=sb; copy.gpr[3]=999U;
    CHECK(mailbox(b,43U) && unchanged(b,&sb,bram) && copy.gpr[3]==999U && output[0]==99U);
    CHECK(db_load(a,NULL,sizeof(original),DB_RAM_BASE,DB_RAM_BASE)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,0U,DB_RAM_BASE,DB_RAM_BASE)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,1U,DB_RAM_BASE,DB_RAM_BASE)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,258U,DB_RAM_BASE,DB_RAM_BASE)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,sizeof(original),UINT32_MAX-1U,UINT32_MAX-1U)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,sizeof(original),DB_RAM_BASE+250U,DB_RAM_BASE+250U)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,sizeof(original),DB_RAM_BASE+1U,DB_RAM_BASE+2U)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,sizeof(original),DB_RAM_BASE,DB_RAM_BASE+1U)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    CHECK(db_load(a,original,sizeof(original),DB_RAM_BASE,DB_RAM_BASE+12U)==DB_INVALID_ARGUMENT && unchanged(a,&sa,aram));
    memset(&r,0xa5,sizeof(r)); uint8_t result_before[sizeof(r)]; memcpy(result_before,&r,sizeof(r));
    CHECK(db_run(a,DB_MAX_BUDGET+1U,&r)==DB_LIMIT_EXCEEDED && memcmp(result_before,&r,sizeof(r))==0 && unchanged(a,&sa,aram));
    memset(output,0x5a,sizeof(output));
    CHECK(db_read_memory(a,UINT32_MAX,output,sizeof(output))==DB_INVALID_ARGUMENT && output[0]==0x5aU);
    CHECK(db_run(a,2U,&r)==DB_OK && r.retired==2U && mailbox(a,42U) && unchanged(b,&sb,bram));
    CHECK(db_reset(b)==DB_OK && db_inspect(b,&copy)==DB_OK && copy.pc==DB_RAM_BASE+32U && copy.retired==0U && copy.pending_branch==0U && mailbox(b,0U));
    CHECK(db_run(b,6U,&r)==DB_OK && r.retired==6U && mailbox(b,43U));
    CHECK(db_reset(a)==DB_OK && mailbox(a,0U) && db_run(a,6U,&r)==DB_OK && mailbox(a,42U));
    const uint8_t branch[]={0x01,0xa0,0x05,0xe1,0x09,0xe1,0x0b,0xe2};
    CHECK(db_load(a,branch,sizeof(branch),DB_RAM_BASE,DB_RAM_BASE)==DB_OK && db_run(a,1U,&r)==DB_OK);
    CHECK(db_inspect(a,&copy)==DB_OK && copy.pending_branch==1U);
    CHECK(db_reset(a)==DB_OK && db_inspect(a,&copy)==DB_OK && copy.pending_branch==0U && copy.branch_target==0U && copy.retired==0U);
    CHECK(db_run(a,3U,&r)==DB_OK && db_inspect(a,&copy)==DB_OK && copy.gpr[1]==5U && copy.gpr[2]==11U);
    CHECK(unchanged(b,&sb,bram));
    if(destroy_a_first) {
        db_destroy(a); a=NULL;
        CHECK(db_reset(b)==DB_OK && db_run(b,6U,&r)==DB_OK && mailbox(b,43U));
    } else {
        db_destroy(b); b=NULL;
        CHECK(db_reset(a)==DB_OK && db_run(a,3U,&r)==DB_OK && db_inspect(a,&copy)==DB_OK && copy.gpr[1]==5U && copy.gpr[2]==11U);
    }
    db_destroy(a); db_destroy(b); db_destroy(NULL); return 0;
}
int main(void) {
    if(strcmp(db_build_identity(),EXPECTED_BUILD_ID)!=0) {
        fputs("Dreamblast runtime identity mismatch\n",stderr); return 73;
    }
    CHECK(journey(1)==0 && journey(0)==0);
    puts("PASS: independent installed consumer; copies, two instances, refusals, reset and both destruction orders"); return 0;
}
