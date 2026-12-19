#include "dreamblast/dreamblast.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#c); return 1; } } while(0)
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
/* Original literals; instruction evidence in cpu.json. Data padding is not executed. */
static const uint16_t case_bra[] = {0xA001,0xE105,0xE109,0xE20B};
static const uint16_t case_add[] = {0xE1FF,0x7101,0x7180,0x717F,0x7101,0xE27F,0xE380};
static const uint16_t case_byte[] = {0xE180,0x2010,0x6200,0x632C,0x0009,0x0009,0x0009,0x0009,0x0009,0xAA55,0xABCD,0x1234};
static const uint16_t case_word[] = {0x6201,0x632D,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x8001};
static const uint16_t case_long[] = {0x6202,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0xCDEF,0x89AB};
static const uint16_t case_store_byte[] = {0x6202,0x7004,0x2020,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0xCDEF,0x89AB,0x2211,0x4433};
static const uint16_t case_store_word[] = {0x6202,0x7004,0x2021,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0xCDEF,0x89AB,0x2211,0x4433};
static const uint16_t case_same_load[] = {0x6002,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0xCDEF,0x89AB};
static const uint16_t case_same_extu[] = {0x6101,0x611D,0x611C,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x8001};
static const uint16_t case_jmp[] = {0x402B,0x7002,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0x0009,0xE209};
static const uint16_t case_loop[] = {0xAFFE,0x0009};
static const uint16_t case_slot_branch[] = {0xA001,0xA001,0x0009,0x0009};
static const uint16_t case_slot_jmp[] = {0xA001,0x402B,0x0009,0x0009};
static const uint16_t case_slot_load[] = {0xA001,0x6112,0x0009,0x0009};
static const uint16_t case_slot_store[] = {0xA001,0x2112,0x0009,0x0009};
static const uint16_t case_missing_slot[] = {0xA000};
static const uint16_t case_odd_target[] = {0x7001,0x402B,0x0009};
static const uint16_t case_out_target[] = {0xE100,0x412B,0x0009};
static const uint16_t case_edge_byte[] = {0x707F,0x706C,0xE2FF,0x2020,0x6100};
static const uint16_t case_edge_word[] = {0x707F,0x706B,0xE2FF,0x2021,0x6101};
static const uint16_t case_edge_long[] = {0x707F,0x7069,0xE2FF,0x2022,0x6102};
static const uint16_t case_unaligned_word[] = {0x7001,0x6101};
static const uint16_t case_unaligned_long[] = {0x7002,0x6102};
static const uint16_t case_out_byte[] = {0xE100,0x6110};
static const uint16_t case_out_word[] = {0xE100,0x6111};
static const uint16_t case_out_long[] = {0xE100,0x6112};
static const uint16_t case_store_unaligned_word[] = {0x7001,0x2011};
static const uint16_t case_store_unaligned_long[] = {0x7002,0x2012};
static const uint16_t case_store_out_byte[] = {0xE100,0x2100};
static const uint16_t case_store_out_word[] = {0xE100,0x2101};
static const uint16_t case_store_out_long[] = {0xE100,0x2102};
static const uint16_t case_fpu[] = {0xF000};
static const uint16_t case_bra_min[] = {0xA800,0x0009};
static const uint16_t case_bra_max[] = {0xA7FF,0x0009};
static int load_words(db_machine *m,const uint16_t *words,size_t count) {
    uint8_t bytes[DB_RAM_SIZE];
    if(count > sizeof(bytes)/2U) return 0;
    for(size_t i=0U;i<count;++i) { bytes[2U*i]=(uint8_t)words[i]; bytes[2U*i+1U]=(uint8_t)(words[i]>>8U); }
    return db_load(m,bytes,count*2U,DB_RAM_BASE,DB_RAM_BASE)==DB_OK;
}
static int equal_state(const db_snapshot *a,const db_snapshot *b) {
    for(unsigned i=0U;i<16U;++i) if(a->gpr[i]!=b->gpr[i]) return 0;
    return a->pc==b->pc && a->retired==b->retired && a->loaded==b->loaded &&
        a->pending_branch==b->pending_branch && a->branch_target==b->branch_target;
}
static int split_case(db_machine *m,const uint16_t *words,size_t count,uint32_t target,uint32_t value,uint32_t expected_r0,uint32_t expected_r1) {
    db_snapshot whole,split,before; db_run_result r; uint8_t a[DB_RAM_SIZE],b[DB_RAM_SIZE];
    CHECK(load_words(m,words,count)); CHECK(db_run(m,3U,&r)==DB_OK && r.stop==DB_STOP_BUDGET && r.retired==3U);
    CHECK(db_inspect(m,&whole)==DB_OK && whole.gpr[0]==expected_r0 && whole.gpr[1]==expected_r1 && db_read_memory(m,DB_RAM_BASE,a,sizeof(a))==DB_OK);
    CHECK(load_words(m,words,count)); CHECK(db_run(m,1U,&r)==DB_OK && r.retired==1U);
    CHECK(db_inspect(m,&before)==DB_OK && before.pc==DB_RAM_BASE+2U && before.pending_branch==1U && before.branch_target==target);
    const uint8_t bad[]={0U}; CHECK(db_load(m,bad,sizeof(bad),DB_RAM_BASE,DB_RAM_BASE)==DB_INVALID_ARGUMENT);
    CHECK(db_run(m,0U,&r)==DB_OK && r.retired==0U);
    CHECK(db_inspect(m,&split)==DB_OK && equal_state(&before,&split));
    CHECK(db_run(m,1U,&r)==DB_OK && r.retired==1U);
    CHECK(db_inspect(m,&split)==DB_OK && split.pc==target && split.pending_branch==0U && split.branch_target==0U && split.gpr[0]==expected_r0 && split.gpr[1]==expected_r1);
    CHECK(db_run(m,1U,&r)==DB_OK && r.retired==1U);
    CHECK(db_inspect(m,&split)==DB_OK && split.gpr[2]==value);
    CHECK(db_read_memory(m,DB_RAM_BASE,b,sizeof(b))==DB_OK && equal_state(&whole,&split) && memcmp(a,b,sizeof(a))==0);
    CHECK(load_words(m,words,count)); CHECK(db_run(m,1U,&r)==DB_OK);
    CHECK(load_words(m,words,count)); CHECK(db_inspect(m,&split)==DB_OK && split.pending_branch==0U && split.branch_target==0U && split.retired==0U);
    return 0;
}
static int stable_fault(db_machine *m,const uint16_t *words,size_t count,uint32_t prefix,db_stop stop,uint32_t address) {
    db_snapshot before,after; db_run_result r; uint8_t a[DB_RAM_SIZE],b[DB_RAM_SIZE];
    CHECK(load_words(m,words,count)); CHECK(db_run(m,prefix,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_inspect(m,&before)==DB_OK && db_read_memory(m,DB_RAM_BASE,a,sizeof(a))==DB_OK);
    for(unsigned i=0U;i<2U;++i) {
        CHECK(db_run(m,1U,&r)==DB_OK && r.stop==stop && r.retired==0U && r.pc==before.pc && r.cumulative_retired==before.retired);
        if(stop==DB_STOP_LOAD_FAULT || stop==DB_STOP_STORE_FAULT || stop==DB_STOP_FETCH_FAULT) CHECK(r.fault_address==address);
        if(stop!=DB_STOP_FETCH_FAULT) CHECK(r.opcode==words[prefix]);
        CHECK(db_inspect(m,&after)==DB_OK && equal_state(&before,&after));
        CHECK(db_read_memory(m,DB_RAM_BASE,b,sizeof(b))==DB_OK && memcmp(a,b,sizeof(a))==0);
        CHECK(db_run(m,0U,&r)==DB_OK && r.retired==0U);
        CHECK(db_inspect(m,&after)==DB_OK && equal_state(&before,&after));
    }
    return 0;
}
#define RUN(a,n) do { CHECK(load_words(m,a,COUNT(a))); CHECK(db_run(m,n,&r)==DB_OK && r.stop==DB_STOP_BUDGET && r.retired==n); CHECK(db_inspect(m,&s)==DB_OK); } while(0)
#define FAULT(a,n,stop,address) CHECK(stable_fault(m,a,COUNT(a),n,stop,address)==0)
int main(void) {
    db_machine *m=NULL; db_run_result r; db_snapshot s; uint8_t ram[DB_RAM_SIZE];
    CHECK(db_create(DB_PROFILE_ID,&m)==DB_OK);
    CHECK(split_case(m,case_bra,COUNT(case_bra),DB_RAM_BASE+6U,11U,DB_MAILBOX,5U)==0);
    CHECK(split_case(m,case_jmp,COUNT(case_jmp),DB_MAILBOX,9U,DB_MAILBOX+2U,0U)==0);
    CHECK(load_words(m,case_add,COUNT(case_add)));
    const uint32_t sums[]={UINT32_MAX,0U,UINT32_C(0xffffff80),UINT32_MAX,0U};
    for(unsigned i=0U;i<COUNT(sums);++i) { CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_BUDGET); CHECK(db_inspect(m,&s)==DB_OK && s.gpr[1]==sums[i]); }
    CHECK(db_run(m,2U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.gpr[2]==127U && s.gpr[3]==UINT32_C(0xffffff80));
    RUN(case_byte,4U); CHECK(s.gpr[2]==UINT32_C(0xffffff80) && s.gpr[3]==128U);
    CHECK(db_read_memory(m,DB_RAM_BASE,ram,sizeof(ram))==DB_OK && ram[19]==0xaaU && ram[20]==0x80U && ram[21]==0xabU);
    RUN(case_word,2U); CHECK(s.gpr[2]==UINT32_C(0xffff8001) && s.gpr[3]==0x8001U);
    RUN(case_long,1U); CHECK(s.gpr[2]==UINT32_C(0x89abcdef));
    RUN(case_same_load,1U); CHECK(s.gpr[0]==UINT32_C(0x89abcdef));
    RUN(case_same_extu,3U); CHECK(s.gpr[1]==1U);
    RUN(case_store_byte,3U); CHECK(db_read_memory(m,DB_RAM_BASE,ram,sizeof(ram))==DB_OK && ram[23]==0x89U && ram[24]==0xefU && ram[25]==0x22U && ram[26]==0x33U && ram[27]==0x44U);
    RUN(case_store_word,3U); CHECK(db_read_memory(m,DB_RAM_BASE,ram,sizeof(ram))==DB_OK && ram[23]==0x89U && ram[24]==0xefU && ram[25]==0xcdU && ram[26]==0x33U && ram[27]==0x44U);
    RUN(case_loop,10U); CHECK(s.pc==DB_RAM_BASE && s.pending_branch==0U && s.retired==10U);
    RUN(case_edge_byte,5U); CHECK(s.gpr[1]==UINT32_MAX && s.gpr[0]==DB_RAM_BASE+255U);
    RUN(case_edge_word,5U); CHECK(s.gpr[1]==UINT32_MAX && s.gpr[0]==DB_RAM_BASE+254U);
    RUN(case_edge_long,5U); CHECK(s.gpr[1]==UINT32_MAX && s.gpr[0]==DB_RAM_BASE+252U);
    FAULT(case_slot_branch,1U,DB_STOP_ILLEGAL_SLOT,0U);
    FAULT(case_slot_jmp,1U,DB_STOP_ILLEGAL_SLOT,0U);
    FAULT(case_slot_load,1U,DB_STOP_LOAD_FAULT,0U);
    FAULT(case_slot_store,1U,DB_STOP_STORE_FAULT,0U);
    FAULT(case_odd_target,3U,DB_STOP_FETCH_FAULT,DB_MAILBOX+1U);
    FAULT(case_out_target,3U,DB_STOP_FETCH_FAULT,0U);
    FAULT(case_unaligned_word,1U,DB_STOP_LOAD_FAULT,DB_MAILBOX+1U);
    FAULT(case_unaligned_long,1U,DB_STOP_LOAD_FAULT,DB_MAILBOX+2U);
    FAULT(case_out_byte,1U,DB_STOP_LOAD_FAULT,0U);
    FAULT(case_out_word,1U,DB_STOP_LOAD_FAULT,0U);
    FAULT(case_out_long,1U,DB_STOP_LOAD_FAULT,0U);
    FAULT(case_store_unaligned_word,1U,DB_STOP_STORE_FAULT,DB_MAILBOX+1U);
    FAULT(case_store_unaligned_long,1U,DB_STOP_STORE_FAULT,DB_MAILBOX+2U);
    FAULT(case_store_out_byte,1U,DB_STOP_STORE_FAULT,0U);
    FAULT(case_store_out_word,1U,DB_STOP_STORE_FAULT,0U);
    FAULT(case_store_out_long,1U,DB_STOP_STORE_FAULT,0U);
    FAULT(case_fpu,0U,DB_STOP_UNSUPPORTED_OPCODE,0U);
    FAULT(case_bra_min,2U,DB_STOP_FETCH_FAULT,DB_RAM_BASE-4092U);
    FAULT(case_bra_max,2U,DB_STOP_FETCH_FAULT,DB_RAM_BASE+4098U);
    const uint8_t missing[]={(uint8_t)case_missing_slot[0],(uint8_t)(case_missing_slot[0]>>8U)};
    CHECK(db_load(m,missing,sizeof(missing),DB_RAM_BASE+254U,DB_RAM_BASE+254U)==DB_OK);
    CHECK(db_run(m,2U,&r)==DB_OK && r.stop==DB_STOP_FETCH_FAULT && r.retired==1U);
    CHECK(db_inspect(m,&s)==DB_OK && s.pc==DB_RAM_BASE+256U && s.pending_branch==1U && s.branch_target==DB_RAM_BASE+258U);
    const db_snapshot pending_slot=s;
    CHECK(db_read_memory(m,DB_RAM_BASE,ram,sizeof(ram))==DB_OK);
    uint8_t repeated_ram[DB_RAM_SIZE];
    CHECK(db_run(m,0U,&r)==DB_OK && r.retired==0U);
    CHECK(db_inspect(m,&s)==DB_OK && equal_state(&pending_slot,&s));
    CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_FETCH_FAULT && r.retired==0U && r.cumulative_retired==1U && r.pc==pending_slot.pc && r.fault_address==pending_slot.pc);
    CHECK(db_inspect(m,&s)==DB_OK && equal_state(&pending_slot,&s));
    CHECK(db_read_memory(m,DB_RAM_BASE,repeated_ram,sizeof(repeated_ram))==DB_OK && memcmp(ram,repeated_ram,sizeof(ram))==0);
    db_destroy(m); puts("PASS: cpu_diagnostics independent widths, extension, branch capture, budget continuation and stable faults"); return 0;
}
