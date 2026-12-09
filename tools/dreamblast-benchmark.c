#include "dreamblast/dreamblast.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TOTAL_WORK UINT32_C(1000000)
int main(int argc,char **argv) {
    if(argc!=3 || strcmp(argv[1],"--chunk")!=0 || argv[2][0]<'0' || argv[2][0]>'9') return 3;
    errno=0; char *end=NULL; const unsigned long value=strtoul(argv[2],&end,10);
    if(errno!=0 || *end!='\0' || value==0UL || value>DB_MAX_BUDGET) return 3;
    const uint32_t chunk=(uint32_t)value;
    const uint8_t program[]={0xfe,0xaf,0x09,0x00}; /* Original admitted case_loop. */
    db_machine *m=NULL; db_snapshot state; uint32_t calls=0U;
    if(db_create(DB_PROFILE_ID,&m)!=DB_OK) return 1;
    if(db_load(m,program,sizeof(program),DB_RAM_BASE,DB_RAM_BASE)!=DB_OK) { db_destroy(m); return 1; }
    uint32_t completed=0U;
    while(completed<TOTAL_WORK) {
        const uint32_t remaining=TOTAL_WORK-completed;
        const uint32_t budget=remaining<chunk?remaining:chunk;
        db_run_result result;
        if(db_run(m,budget,&result)!=DB_OK || result.requested!=budget ||
           result.retired!=budget || result.cumulative_retired!=(uint64_t)completed+budget ||
           result.stop!=DB_STOP_BUDGET) {
            db_destroy(m); return 1;
        }
        completed+=budget;
        ++calls;
    }
    if(db_inspect(m,&state)!=DB_OK) { db_destroy(m); return 1; }
    uint8_t ram[DB_RAM_SIZE];
    if(db_read_memory(m,DB_RAM_BASE,ram,sizeof(ram))!=DB_OK) { db_destroy(m); return 1; }
    int unchanged=memcmp(ram,program,sizeof(program))==0;
    for(size_t i=sizeof(program);i<sizeof(ram);++i) if(ram[i]!=0U) unchanged=0;
    printf("{\"schema\":1,\"build_identity\":\"%s\",\"api_revision\":%" PRIu32 ",\"profile\":\"%s\",\"work_unit\":\"retired-instruction\",\"fixture_hex\":\"feaf0900\",\"total_work\":%" PRIu32 ",\"chunk\":%" PRIu32 ",\"calls\":%" PRIu32 ",\"retired\":%" PRIu64 ",\"pc\":%" PRIu32 ",\"pending_branch\":%" PRIu32 ",\"branch_target\":%" PRIu32 ",\"mailbox\":%u,\"ram_unchanged\":%s,\"gpr\":[",db_build_identity(),DB_API_REVISION,DB_PROFILE_ID,TOTAL_WORK,chunk,calls,state.retired,state.pc,state.pending_branch,state.branch_target,(unsigned)ram[20],unchanged?"true":"false");
    for(unsigned i=0U;i<16U;++i) printf("%s%" PRIu32,i==0U?"":",",state.gpr[i]);
    puts("]}"); db_destroy(m); return 0;
}
