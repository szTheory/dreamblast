/* Original independent literals for observed compiler needs. Renesas SH-4
 * Software Manual Rev6 §§9.6, 9.11, 9.56, 9.57, 9.59 and TST immediate description.
 * https://www.renesas.com/en/document/mas/sh-4-software-manual
 */
#include <dreamblast/dreamblast.h>
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { (void)fprintf(stderr,"line %d: %s\n",__LINE__,#c); return 1; } } while (0)
#define LOAD(a) CHECK(load(m,(a),sizeof(a)/sizeof((a)[0])))
static int load(db_machine *m, const uint16_t *words, size_t count)
{
    uint8_t bytes[2048];
    if (count > sizeof(bytes)/2U) return 0;
    for (size_t i=0U;i<count;++i) { bytes[2U*i]=(uint8_t)words[i];bytes[2U*i+1U]=(uint8_t)(words[i]>>8U); }
    return db_load(m,bytes,count*2U,DB_SCENE_ENTRY,DB_SCENE_ENTRY)==DB_OK;
}
int main(void)
{
    db_machine *m=NULL; db_run_result r; db_snapshot s,before;
    uint8_t bytes[4];
    CHECK(db_create(DB_SCENE_PROFILE_ID,&m)==DB_OK);
    const uint16_t literal[]={0xe000U,0x9101U,0x9200U,0x0009U,0x8001U};
    LOAD(literal); CHECK(db_run(m,3U,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_inspect(m,&s)==DB_OK && s.gpr[1]==UINT32_C(0xffff8001) && s.gpr[2]==UINT32_C(0xffff8001));
    const uint16_t tst[]={0xe080U,0xc880U,0xc800U,0xc801U};
    LOAD(tst); CHECK(db_run(m,2U,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_inspect(m,&s)==DB_OK && s.t==0U && s.gpr[0]==UINT32_C(0xffffff80));
    CHECK(db_run(m,1U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.t==1U);
    CHECK(db_run(m,1U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.t==1U && s.gpr[0]==UINT32_C(0xffffff80));
    const uint16_t bt[]={0xe000U,0xc800U,0x8901U,0xe107U,0xe109U,0xe20bU};
    LOAD(bt); CHECK(db_run(m,4U,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_inspect(m,&s)==DB_OK && s.gpr[1]==0U && s.gpr[2]==11U && s.pending_branch==0U);
    const uint16_t bt_not[]={0xe080U,0xc880U,0x8901U,0xe107U};
    LOAD(bt_not); CHECK(db_run(m,4U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.gpr[1]==7U);
    const uint16_t bt_min[]={0xc800U,0x8980U};
    LOAD(bt_min); CHECK(db_run(m,2U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.pc==DB_SCENE_ENTRY-250U);
    const uint16_t bt_max[]={0xc800U,0x897fU};
    LOAD(bt_max); CHECK(db_run(m,2U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.pc==DB_SCENE_ENTRY+260U);
    const uint16_t bfs[]={0xe001U,0xc801U,0x8f01U,0xc800U,0xe109U,0xe20bU};
    LOAD(bfs); CHECK(db_run(m,3U,&r)==DB_OK && db_inspect(m,&s)==DB_OK);
    CHECK(s.pending_branch==1U && s.pc==DB_SCENE_ENTRY+6U && s.branch_target==DB_SCENE_ENTRY+10U);
    before=s; CHECK(db_run(m,0U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && memcmp(&s,&before,sizeof(s))==0);
    CHECK(db_run(m,1U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.t==1U && s.pc==DB_SCENE_ENTRY+10U && s.pending_branch==0U);
    CHECK(db_run(m,1U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.gpr[1]==0U && s.gpr[2]==11U);
    const uint16_t bfs_not[]={0xe000U,0xc801U,0x8f01U,0xe107U,0xe209U,0xe20bU};
    LOAD(bfs_not); CHECK(db_run(m,3U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.pending_branch==1U && s.branch_target==DB_SCENE_ENTRY+8U);
    CHECK(db_run(m,2U,&r)==DB_OK && db_inspect(m,&s)==DB_OK && s.gpr[1]==7U && s.gpr[2]==9U);
    const uint16_t bad_slot[]={0x8f00U,0x8900U};
    LOAD(bad_slot); CHECK(db_run(m,2U,&r)==DB_OK && r.stop==DB_STOP_ILLEGAL_SLOT && r.retired==1U);
    const uint16_t literal_slot[]={0x8f00U,0x9100U};
    LOAD(literal_slot); CHECK(db_run(m,2U,&r)==DB_OK && r.stop==DB_STOP_ILLEGAL_SLOT && r.retired==1U);
    const uint16_t fault_slot[]={0x8f00U,0x2102U};
    LOAD(fault_slot); CHECK(db_run(m,1U,&r)==DB_OK && db_inspect(m,&before)==DB_OK);
    CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_STORE_FAULT && r.retired==0U);
    CHECK(db_inspect(m,&s)==DB_OK && memcmp(&s,&before,sizeof(s))==0);
    const uint16_t push[]={0xe201U,0x2f26U};
    LOAD(push); CHECK(db_run(m,2U,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_inspect(m,&s)==DB_OK && s.gpr[15]==DB_SCENE_STACK-4U);
    CHECK(db_read_memory(m,DB_SCENE_STACK-4U,bytes,4U)==DB_OK && memcmp(bytes,(uint8_t[4]){1U,0U,0U,0U},4U)==0);
    const uint16_t push_same[]={0x2ff6U};
    LOAD(push_same); CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_read_memory(m,DB_SCENE_STACK-4U,bytes,4U)==DB_OK && memcmp(bytes,(uint8_t[4]){0xfcU,0xffU,0xffU,0x8cU},4U)==0);
    const uint16_t bad_push[]={0xe101U,0x2116U};
    LOAD(bad_push); CHECK(db_run(m,1U,&r)==DB_OK && db_inspect(m,&before)==DB_OK);
    CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_STORE_FAULT && r.retired==0U && r.fault_address==UINT32_C(0xfffffffd));
    CHECK(db_inspect(m,&s)==DB_OK && memcmp(&s,&before,sizeof(s))==0);
    const uint16_t store[]={0xd103U,0xe2ffU,0x112fU,0x0009U,0x0009U,0x0009U,0x0009U,0x0009U,0x0100U,0x8c04U};
    LOAD(store); CHECK(db_run(m,3U,&r)==DB_OK && r.stop==DB_STOP_BUDGET);
    CHECK(db_read_memory(m,UINT32_C(0x8c04013c),bytes,4U)==DB_OK && memcmp(bytes,(uint8_t[4]){255U,255U,255U,255U},4U)==0);
    const uint16_t bad_store[]={0xe101U,0xe201U,0x112fU};
    LOAD(bad_store); CHECK(db_run(m,2U,&r)==DB_OK && db_inspect(m,&before)==DB_OK);
    CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_STORE_FAULT && r.fault_address==61U && r.retired==0U);
    CHECK(db_inspect(m,&s)==DB_OK && memcmp(&s,&before,sizeof(s))==0);
    db_destroy(m);
    CHECK(db_create(DB_PROFILE_ID,&m)==DB_OK);
    const uint16_t added[]={0x1000U,0x9000U,0xc800U,0x8900U,0x8f00U,0x2ff6U,
        /* Phase 12 scene system forms stay undecoded in the diagnostic profile: RTE,
         * TRAPA, MOV.L @Rm+,Rn, then LDC, LDC.L, STC and STC.L for SR, VBR, SSR, SPC and SGR. */
        0x002bU,0xc315U,0x6546U,0x410eU,0x412eU,0x413eU,0x414eU,0x4107U,0x4127U,0x4137U,0x4147U,
        0x0102U,0x0122U,0x0132U,0x0142U,0x013aU,0x4103U,0x4123U,0x4133U,0x4143U,0x4132U};
    for(size_t i=0U;i<sizeof(added)/sizeof(added[0]);++i) {
        const uint8_t code[]={(uint8_t)added[i],(uint8_t)(added[i]>>8U)};
        CHECK(db_load(m,code,2U,DB_RAM_BASE,DB_RAM_BASE)==DB_OK);
        CHECK(db_run(m,1U,&r)==DB_OK && r.stop==DB_STOP_UNSUPPORTED_OPCODE && r.retired==0U);
    }
    db_destroy(m); (void)puts("PASS: compiled_cpu_support independent literals, delays, faults and profile isolation"); return 0;
}
