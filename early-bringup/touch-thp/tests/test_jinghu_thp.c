// SPDX-License-Identifier: Apache-2.0
// Pure host checks. All input is synthetic, and output goes to a private pipe.
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "jinghu_thp_decode.h"
#define JINGHU_PACKET_ONLY
#define JINGHU_TEST_NATIVE_TOUCH
#include "jinghu_thp.inc"

static struct thp_decoder d;
static int16_t matrix[THP_CELLS];
static int ids[MAX_SLOTS],fds[2];
static void baseline(void){
    thp_reset(&d);
    memset(matrix,0,sizeof matrix);
    for(int i=0;i<CALIB_FRAMES;i++)thp_decode(&d,matrix);
    assert(thp_publish(fds[1],&d,ids)==0);
}
static void report(int down,int up,int key){
    assert(thp_publish(fds[1],&d,ids)==1);
    struct input_event b[80];
    ssize_t n=read(fds[0],b,sizeof b);
    assert(n>0 && n%sizeof(*b)==0);
    int count=n/sizeof(*b),sync=0;
    for(int i=0;i<count;i++){
        if(b[i].type==EV_KEY && b[i].code==BTN_TOUCH){
            assert(i==0 && key==b[i].value);
            key=-1;
        }
        if(b[i].type==EV_ABS && b[i].code==ABS_MT_TRACKING_ID){
            if(b[i].value==-1)up--;
            else {assert(b[i].value>0 && b[i].value<=65535);down--;}
        }
        if(b[i].type==EV_SYN){
            assert(i==count-1 && b[i].code==SYN_REPORT);
            sync++;
        }
    }
    assert(key==-1 && !down && !up && sync==1);
}
static void confirm(void){
    thp_decode(&d,matrix);
    assert(thp_publish(fds[1],&d,ids)==0);
    thp_decode(&d,matrix);
}
static void write_text(const char *path,const char *text){
    int fd=open(path,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    assert(fd>=0);
    size_t len=strlen(text);
    assert(write(fd,text,len)==(ssize_t)len);
    close(fd);
}
static void test_native_touch_helpers(void){
    char tmpl[]="/tmp/jinghu-touch-test-XXXXXX";
    char *root=mkdtemp(tmpl);
    assert(root!=NULL);
    char p[320],ev3[256],ev5[256],raw[256];
    int tries=0;
    // Missing goodix_ts returns -ENOENT after bounded attempts.
    assert(goodix_find_event_in(root,3,0,&tries)==-ENOENT && tries==3);
    // Create event3 (pwrkey) and event5 (goodix_ts) -> must detect event5.
    snprintf(p,sizeof p,"%s/event3",root); assert(!mkdir(p,0700));
    snprintf(ev3,sizeof ev3,"%s/event3/device",root); assert(!mkdir(ev3,0700));
    snprintf(p,sizeof p,"%s/name",ev3); write_text(p,"pwrkey\n");
    snprintf(p,sizeof p,"%s/event5",root); assert(!mkdir(p,0700));
    snprintf(ev5,sizeof ev5,"%s/event5/device",root); assert(!mkdir(ev5,0700));
    snprintf(p,sizeof p,"%s/name",ev5); write_text(p,"goodix_ts\n");
    assert(goodix_find_event_in(root,3,0,&tries)==5 && tries==1);
    // enable_touch_raw missing -> bounded retry returns -ENOENT.
    snprintf(raw,sizeof raw,"%s/enable_touch_raw",root);
    struct goodix_raw_result r=goodix_disable_raw_mode(raw,3,0);
    assert(r.rc==-ENOENT && r.tries==3);
    // enable_touch_raw present -> writes 0 and reads back 0.
    write_text(raw,"1\n");
    r=goodix_disable_raw_mode(raw,3,0);
    assert(r.rc==0 && r.tries==1 && !strcmp(r.readback,"0"));
    // Monitor: already 0 -> returns 0.
    int dirfd=open(root,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    assert(dirfd>=0);
    char before[16]={0},after[16]={0};
    assert(goodix_ensure_raw_zero_at(dirfd,"enable_touch_raw",before,sizeof before,after,sizeof after)==0);
    assert(!strcmp(before,"0") && !strcmp(after,"0"));
    // Monitor: simulated ESD/wake reset back to 1 -> auto re-zeroes and returns 1.
    write_text(raw,"1\n");
    assert(goodix_ensure_raw_zero_at(dirfd,"enable_touch_raw",before,sizeof before,after,sizeof after)==1);
    assert(!strcmp(before,"1") && !strcmp(after,"0"));
    // Verify file now holds 0.
    assert(goodix_read_trimmed_at(dirfd,"enable_touch_raw",after,sizeof after)==1 && !strcmp(after,"0"));
    close(dirfd);
    // Brightness reader: 0 -> off, 2196 -> on, invalid -> -1.
    char bl_path[256];
    snprintf(bl_path,sizeof bl_path,"%s/actual_brightness",root);
    write_text(bl_path,"0\n");
    int bl_fd=open(bl_path,O_RDONLY|O_CLOEXEC);
    assert(bl_fd>=0 && thp_read_brightness(bl_fd)==0);
    write_text(bl_path,"2196\n");
    assert(thp_read_brightness(bl_fd)==2196);
    write_text(bl_path,"bad\n");
    assert(thp_read_brightness(bl_fd)==-1);
    close(bl_fd);
    assert(thp_read_brightness(-1)==-1);
    unlink(bl_path);
    // Cleanup temp tree.
    unlink(raw);
    snprintf(p,sizeof p,"%s/name",ev3); unlink(p); rmdir(ev3);
    snprintf(p,sizeof p,"%s/event3",root); rmdir(p);
    snprintf(p,sizeof p,"%s/name",ev5); unlink(p); rmdir(ev5);
    snprintf(p,sizeof p,"%s/event5",root); rmdir(p);
    rmdir(root);
}
int main(void){
    assert(!pipe(fds));
    unsigned char packet[THP_STRIDE]={0},*p=packet+THP_HEADER;
    assert(thp_unpack(packet,matrix)<0);
    p[0]=128;p[4]=1;
    assert(thp_unpack(packet,matrix)<0);
    p[4]=255;
    assert(thp_unpack(packet,matrix)<0);
    p[4]=32;p[THP_MATRIX]=9;
    assert(thp_unpack(packet,matrix)==0 && matrix[0]==9);
    for(int r=0;r<THP_ROWS;r+=THP_ROWS-1){
        for(int c=0;c<THP_COLS;c+=THP_COLS-1){
            baseline();
            matrix[r*THP_COLS+c]=-300;
            confirm();
            report(1,0,1);
            assert(d.active_slots==1 && d.last_max_pos>=250 && d.last_max_neg>=0);
            assert(d.slots[0].out_x==(c?INPUT_W-1:0) && d.slots[0].out_y==(r?0:INPUT_H-1));
            memset(matrix,0,sizeof matrix);
            thp_decode(&d,matrix);
            report(0,0,-1);
            thp_decode(&d,matrix);
            report(0,1,0);
            assert(d.active_slots==0);
        }
    }
    baseline();
    for(int i=0;i<THP_COLS;i++)matrix[THP_COLS+i]=-1000;
    confirm();
    assert(thp_publish(fds[1],&d,ids)==0);
    memset(matrix,0,sizeof matrix);
    for(int i=0;i<10;i++)matrix[THP_COLS*12+i*7]=-310;
    confirm();
    report(10,0,1);
    assert(!thp_is_saturated(&d));
    int first=ids[0];
    matrix[THP_COLS*12]=0;
    matrix[THP_COLS*12+1]=-310;
    thp_decode(&d,matrix);
    report(0,0,-1);
    assert(ids[0]==first && d.slots[0].out_x>0);
    // Baseline-shift saturation after panel resume (10 slots, peak > 2000) triggers saturation detector.
    for(int i=0;i<10;i++)matrix[THP_COLS*12+i*7]=-5000;
    thp_decode(&d,matrix);
    report(0,0,-1);
    assert(thp_is_saturated(&d));
    thp_reset(&d);
    assert(!thp_is_saturated(&d));
    report(0,10,0);
    assert(thp_publish(fds[1],&d,ids)==0);
    close(fds[0]);close(fds[1]);
    test_native_touch_helpers();
    puts("PASS: THP frame bounds, four corners, noise, debounce, ten fingers, drag IDs, release, reset, native touch probe/raw-reset");
    return 0;
}
