/* SPDX-License-Identifier: Apache-2.0 */
#include "stage1_router.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct mock {
    const char *root;
    int count;
    int fail;
    const char *expected_hwid_args;
};

static int record(const char *rel, const char *args, void *data) {
    struct mock *m = data;
    char path[640];
    int len = snprintf(path,sizeof(path),"%s/%s",m->root,rel);
    assert(len>0 && (size_t)len<sizeof(path) && access(path,R_OK)==0);
    const char *name=strrchr(rel,'/');
    assert(name && strcmp(name,"/kmod_protect.ko") && strcmp(name,"/xring-xhci-hcd.ko"));
    m->count++;
    if (!strcmp(name,"/hwid.ko"))
        assert(!strcmp(args, m->expected_hwid_args));
    else assert(!args[0]);
    if (!strcmp(name,"/dw_wdt.ko")) return -EEXIST;
    return m->fail && m->count==2 ? -ENOENT : 0;
}
int main(int argc,char **argv) {
    assert(argc==3);
    FILE *fp=fopen(argv[2],"r");
    char cmd[8192];
    assert(fp && fgets(cmd,sizeof(cmd),fp));
    fclose(fp);
    struct mock m={argv[1],0,0,"project=0x2 project_name=jinghu hwid_value=0x90000 hwversion=2.9.0"};
    stage1_mod_stats_t st;
    assert(!stage1_load_jinghu_modules("/lib/modules",cmd,record,&m,&st));
    assert(st.loaded==34 && st.attempted==34 && m.count==34 && st.dw_wdt_loaded && st.hwid_param_injected);
    m.count=0;
    m.expected_hwid_args="project=0x2 project_name=jinghu hwid_value=0xa0001 hwversion=3.0.1";
    assert(!stage1_load_jinghu_modules("/lib/modules",
        "hwid.project=0x2 hwid.project_name=jinghu hwid.hwid_value=0xa0001 hwid.hwversion=3.0.1",
        record,&m,&st));
    assert(st.loaded==34 && st.attempted==34 && m.count==34 && st.dw_wdt_loaded && st.hwid_param_injected);
    m.count=0;
    m.fail=1;
    m.expected_hwid_args="project=0x2 project_name=jinghu hwid_value=0x90000 hwversion=2.9.0";
    assert(stage1_load_jinghu_modules("/lib/modules",cmd,record,&m,&st)<0);
    assert(st.loaded==33 && st.dw_wdt_loaded && m.count==34);
    m.count=0;
    assert(stage1_load_jinghu_modules("/lib/modules","hwid.project=O1_jinghu",record,&m,&st)<0);
    char *name=strstr(cmd,"project_name=jinghu");
    assert(name);
    memcpy(name,"project_name=dijun ",19);
    assert(stage1_load_jinghu_modules("/lib/modules",cmd,record,&m,&st)<0);
    assert(!m.count && !st.attempted);
    puts("PASS O80 34 paths, HWID (known + new batch), WDT EEXIST, failed load, wrong model");
    return 0;
}
