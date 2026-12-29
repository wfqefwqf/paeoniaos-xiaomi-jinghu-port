// SPDX-License-Identifier: Apache-2.0
// O80/Xiaomi touch ID 0 only. The ring and contacts stay in the worker.
// There is no input socket, host command path, or coordinate logging.
#if !defined(JINGHU_PACKET_ONLY) || defined(JINGHU_TEST_NATIVE_TOUCH)
struct goodix_raw_result {
    int rc;
    int tries;
    char readback[16];
};

static int goodix_read_trimmed_at(int dirfd,const char *path,char *buf,size_t size){
    int fd=openat(dirfd,path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0)return -errno;
    ssize_t n=read(fd,buf,size-1);
    int saved=errno;
    close(fd);
    if(n<0)return -saved;
    buf[n]=0;
    while(n>0 && (buf[n-1]=='\r'||buf[n-1]=='\n'))buf[--n]=0;
    return (int)n;
}

static int goodix_find_event_in(const char *sys_input_dir,int max_attempts,
                                unsigned sleep_us,int *tries_out){
    int tries=0;
    for(int attempt=0;attempt<max_attempts;attempt++){
        tries=attempt+1;
        for(int i=0;i<32;i++){
            char sys[256],name[64];
            int n=snprintf(sys,sizeof sys,"%s/event%d/device/name",sys_input_dir,i);
            if(n<=0 || (size_t)n>=sizeof sys)continue;
            if(goodix_read_trimmed_at(AT_FDCWD,sys,name,sizeof name)>=1 &&
               !strcmp(name,"goodix_ts")){
                if(tries_out)*tries_out=tries;
                return i;
            }
        }
        if(attempt+1<max_attempts && sleep_us)usleep(sleep_us);
    }
    if(tries_out)*tries_out=tries;
    return -ENOENT;
}

static struct goodix_raw_result goodix_disable_raw_mode(const char *raw_path,
                                                        int max_attempts,
                                                        unsigned sleep_us){
    struct goodix_raw_result res={.rc=-ENOENT,.tries=0,.readback="?"};
    for(int attempt=0;attempt<max_attempts;attempt++){
        res.tries=attempt+1;
        int fd=open(raw_path,O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
        if(fd<0){
            res.rc=-errno;
            if(attempt+1<max_attempts && sleep_us)usleep(sleep_us);
            continue;
        }
        ssize_t sent=write(fd,"0\n",2);
        int werr=(sent==2)?0:(sent<0?errno:EIO);
        close(fd);
        if(werr){
            res.rc=-werr;
            if(attempt+1<max_attempts && sleep_us)usleep(sleep_us);
            continue;
        }
        char state[16]={0};
        int rlen=goodix_read_trimmed_at(AT_FDCWD,raw_path,state,sizeof state);
        if(rlen>=1){
            snprintf(res.readback,sizeof res.readback,"%.15s",state);
            if(!strcmp(state,"0")){
                res.rc=0;
                return res;
            }
            res.rc=-EAGAIN;
        }else{
            snprintf(res.readback,sizeof res.readback,"err:%d",rlen);
            res.rc=rlen<0?rlen:-EIO;
        }
        if(attempt+1<max_attempts && sleep_us)usleep(sleep_us);
    }
    return res;
}

// Returns 0 if already "0", 1 if reset from non-"0" back to "0", or <0 on error.
static int goodix_ensure_raw_zero_at(int dirfd,const char *rel_path,
                                     char *before_out,size_t before_sz,
                                     char *after_out,size_t after_sz){
    if(before_out && before_sz)snprintf(before_out,before_sz,"?");
    if(after_out && after_sz)snprintf(after_out,after_sz,"?");
    char state[16]={0};
    int rlen=goodix_read_trimmed_at(dirfd,rel_path,state,sizeof state);
    if(rlen<1)return rlen<0?rlen:-EIO;
    if(before_out && before_sz)snprintf(before_out,before_sz,"%.15s",state);
    if(!strcmp(state,"0")){
        if(after_out && after_sz)snprintf(after_out,after_sz,"0");
        return 0;
    }
    int fd=openat(dirfd,rel_path,O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0)return -errno;
    ssize_t sent=write(fd,"0\n",2);
    int werr=(sent==2)?0:(sent<0?errno:EIO);
    close(fd);
    if(werr)return -werr;
    memset(state,0,sizeof state);
    rlen=goodix_read_trimmed_at(dirfd,rel_path,state,sizeof state);
    if(rlen<1)return rlen<0?rlen:-EIO;
    if(after_out && after_sz)snprintf(after_out,after_sz,"%.15s",state);
    return !strcmp(state,"0")?1:-EAGAIN;
}
#endif
#ifndef JINGHU_PACKET_ONLY
#include <sys/prctl.h>
enum { THP_BUFFERS = 10, THP_RING_SIZE = THP_BUFFERS * THP_STRIDE };
struct thp_hw {
    uint16_t x, y, rx, tx;
    uint8_t scale, pages, slots, raw_pages, raw_slots, reserved[8];
    char config[64], driver[64], fw[64];
    uint8_t temp;
};
_Static_assert(sizeof(struct thp_hw)==214,"Xiaomi HARDWARE_PARAM_CMD");
struct thp_status {
    _Atomic int state, calib, rate_rc, max_pos, max_neg, active_slots, rearm_reason;
    _Atomic unsigned frames, invalid, reports, downs, ups, restarts;
};
static struct thp_status *touch_health;
static unsigned char *touch_ring;
static int touch_source=-1,touch_dest=-1,touch_mode=-1,touch_rate=-1,touch_bl=-1;

static int thp_node(const char *sys,const char *path){
    if(chrdev(sys,path))return -1;
    int fd=open(path,O_RDWR|O_CLOEXEC|O_NOFOLLOW);
    if(unlink(path)){if(fd>=0)close(fd);return -1;}
    return fd;
}

static int thp_setup(void){
    int old_event=o80_event;
    char name[64]={0},ev_sys[128],old_path[64];
    if(old_event<0)return -1;
    snprintf(ev_sys,sizeof ev_sys,"/sys/class/input/event%d/device/name",old_event);
    snprintf(old_path,sizeof old_path,"/dev/input/event%d",old_event);
    if(field(ev_sys,name,sizeof name)<1 ||
       strcmp(name,"goodix_ts") || sysconf(_SC_PAGESIZE)!=4096)return -1;
    int in=thp_node("/sys/class/misc/xiaomi-touch/dev","/dev/o80-thp");
    if(in<0)return -2;
    int rc=-3,out=-1,mode=-1,rate=-1,bl=-1;
    struct thp_hw hw={0};
    if(ioctl(in,_IO(0x54,3),0) || ioctl(in,_IOR(0x54,1,struct thp_hw),&hw))goto fail;
    rc=-4;
    if(hw.x!=2136 || hw.y!=3200 || hw.rx!=THP_ROWS || hw.tx!=THP_COLS ||
       hw.scale!=10 || hw.pages!=3 || hw.slots!=THP_BUFFERS ||
       strncmp(hw.config,"jinghu_goodix_thp_config.ini",sizeof hw.config))goto fail;
    rc=-5;
    if(ioctl(in,_IO(0x54,2),1))goto fail;
    touch_ring=mmap(NULL,THP_RING_SIZE,PROT_READ,MAP_SHARED,in,0);
    if(touch_ring==MAP_FAILED){touch_ring=NULL;goto fail;}
    madvise(touch_ring,THP_RING_SIZE,MADV_DONTDUMP);
    rc=-6;
    mode=open("/sys/class/touch/touch_dev/enable_touch_raw",O_RDWR|O_CLOEXEC|O_NOFOLLOW);
    if(mode<0)goto fail;
    for(int n=0;n<20 && rate<0;n++){
        rate=open("/sys/devices/platform/goodix_ts.0/debug_log",O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
        if(rate<0 && errno==ENOENT)usleep(10000);
        else break;
    }
    bl=open("/sys/class/backlight/panel0-backlight/actual_brightness",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    struct thp_status *status=mmap(NULL,sizeof(*status),PROT_READ|PROT_WRITE,
                                   MAP_SHARED|MAP_ANONYMOUS,-1,0);
    if(status==MAP_FAILED)goto fail;
    status->rate_rc=rate>=0?0:-errno;
    touch_health=status;
    rc=-7;
    out=thp_node("/sys/class/misc/uinput/dev","/dev/o80-uinput");
    if(out<0)goto fail;
    /* Match the stock goodix_ts identity so Harmony applies the 7U panel's
     * native 21360x32000-to-landscape transform exactly once. */
    struct uinput_setup spec={.id={.bustype=BUS_HOST,.vendor=0xBEEF,.product=0xDEAD,.version=10427}};
    strcpy(spec.name,"goodix_ts");
    if(ioctl(out,UI_SET_EVBIT,EV_KEY)||ioctl(out,UI_SET_EVBIT,EV_ABS)||
       ioctl(out,UI_SET_KEYBIT,BTN_TOUCH)||ioctl(out,UI_SET_KEYBIT,BTN_TOOL_FINGER)||
       ioctl(out,UI_SET_KEYBIT,KEY_POWER)||ioctl(out,UI_SET_KEYBIT,KEY_WAKEUP)||
       ioctl(out,UI_SET_KEYBIT,KEY_GOTO)||
       ioctl(out,UI_SET_PROPBIT,INPUT_PROP_DIRECT))goto fail;
    static const struct {int code,max,res;} axes[]={
        {ABS_X,INPUT_W-1,0},{ABS_Y,INPUT_H-1,0},
        {ABS_MT_POSITION_X,INPUT_W-1,0},{ABS_MT_POSITION_Y,INPUT_H-1,0},
        {ABS_MT_SLOT,MAX_SLOTS-1,0},{ABS_MT_TRACKING_ID,65535,0},
        {ABS_MT_TOUCH_MAJOR,255,0},{ABS_MT_WIDTH_MAJOR,100,0},
        {ABS_MT_WIDTH_MINOR,100,0},{ABS_MT_PRESSURE,65535,0}
    };
    for(unsigned i=0;i<sizeof axes/sizeof *axes;i++){
        struct uinput_abs_setup a={.code=axes[i].code,
            .absinfo={.maximum=axes[i].max,.resolution=axes[i].res}};
        if(ioctl(out,UI_SET_ABSBIT,a.code)||ioctl(out,UI_ABS_SETUP,&a))goto fail;
    }
    if(ioctl(out,UI_DEV_SETUP,&spec)||ioctl(out,UI_DEV_CREATE))goto fail;
    rc=-8;
    for(int n=0;n<30;n++){
        char sys[128],path[64];
        for(int i=0;i<32;i++){
            if(i==old_event)continue;
            snprintf(sys,sizeof sys,"/sys/class/input/event%d/device/name",i);
            if(field(sys,name,sizeof name)<1||strcmp(name,spec.name))continue;
            snprintf(path,sizeof path,"/dev/input/event%d",i);
            snprintf(sys,sizeof sys,"/sys/class/input/event%d/dev",i);
            const char *label="u:object_r:dev_input_file:s0";
            if(make_node(sys,path,0660))goto fail;
            // Remove only the duplicate node from the volatile /dev directory.
            if(chown(path,0,6696)||lsetxattr(path,"security.selinux",label,strlen(label),XATTR_CREATE)||
               unlink(old_path)){unlink(path);goto fail;}
            touch_source=in;touch_dest=out;touch_mode=mode;touch_rate=rate;touch_bl=bl;o80_event=i;
            return 0;
        }
        usleep(10000);
    }
fail:
    if(touch_health){munmap(touch_health,sizeof(*touch_health));touch_health=NULL;}
    if(touch_ring){munmap(touch_ring,THP_RING_SIZE);touch_ring=NULL;}
    if(bl>=0)close(bl);
    if(rate>=0)close(rate);
    if(mode>=0)close(mode);
    if(out>=0)close(out);
    close(in);
    return rc;
}

// The current raw-matrix path never receives Goodix frames on this board.
// Restore the kernel's native Goodix coordinate reporter and leave the
// dynamically detected goodix_ts eventN visible to Harmony.
__attribute__((unused))
static int native_touch_setup(int event_id){
    char sys[128],path[64],name[64]={0};
    int find_tries=0;
    if(event_id<0){
        event_id=goodix_find_event_in("/sys/class/input",10,100000,&find_tries);
        if(event_id<0){
            trace("O80_NATIVE_TOUCH_RAW event=-1 rc=%d tries=%d readback=?",event_id,find_tries);
            return event_id;
        }
        o80_event=event_id;
    }
    snprintf(sys,sizeof sys,"/sys/class/input/event%d/device/name",event_id);
    if(field(sys,name,sizeof name)<1 || strcmp(name,"goodix_ts")){
        trace("O80_NATIVE_TOUCH_RAW event=%d rc=-1 tries=0 readback=mismatch",event_id);
        return -ENODEV;
    }
    struct goodix_raw_result raw=goodix_disable_raw_mode(
        "/sys/class/touch/touch_dev/enable_touch_raw",30,100000);
    trace("O80_NATIVE_TOUCH_RAW event=%d rc=%d tries=%d readback=%.15s",
          event_id,raw.rc,raw.tries,raw.readback);
    if(raw.rc)return raw.rc;
    snprintf(path,sizeof path,"/dev/input/event%d",event_id);
    int input=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    if(input<0)return -errno;
    native_touch_fd=input;
    o80_event=event_id;
    return 0;
}

#endif
// At most 7 events per slot, two keys, two compatibility axes, one sync.
static int thp_publish(int out,const struct thp_decoder *d,int ids[MAX_SLOTS]){
    struct input_event events[7*MAX_SLOTS+5];
    size_t n=0;
    int old=0,now=0,first=-1;
    for(int i=0;i<MAX_SLOTS;i++){
        old+=ids[i]!=0;
        if(d->slots[i].confirmed){if(first<0)first=i;now++;}
    }
    if(!old&&!now)return 0;
#define THP_EV(t,c,v) (events[n++]=(struct input_event){.type=(t),.code=(c),.value=(v)})
    if(!old||!now){
        THP_EV(EV_KEY,BTN_TOUCH,!!now);
        THP_EV(EV_KEY,BTN_TOOL_FINGER,!!now);
    }
    for(int i=0;i<MAX_SLOTS;i++){
        const struct slot_state *s=&d->slots[i];
        int id=s->confirmed?s->tracking_id:0;
        if(!id&&!ids[i])continue;
        THP_EV(EV_ABS,ABS_MT_SLOT,i);
        if(ids[i]!=id){
            if(ids[i])THP_EV(EV_ABS,ABS_MT_TRACKING_ID,-1);
            if(id)THP_EV(EV_ABS,ABS_MT_TRACKING_ID,id);
            ids[i]=id;
        }
        if(!id)continue;
        THP_EV(EV_ABS,ABS_MT_POSITION_X,s->out_x);
        THP_EV(EV_ABS,ABS_MT_POSITION_Y,s->out_y);
        THP_EV(EV_ABS,ABS_MT_TOUCH_MAJOR,20);
        THP_EV(EV_ABS,ABS_MT_PRESSURE,s->pressure);
    }
    if(first>=0){
        THP_EV(EV_ABS,ABS_X,d->slots[first].out_x);
        THP_EV(EV_ABS,ABS_Y,d->slots[first].out_y);
    }
    THP_EV(EV_SYN,SYN_REPORT,0);
#undef THP_EV
    for(size_t off=0;off<n;){
        ssize_t sent=write(out,events+off,(n-off)*sizeof(*events));
        if(sent<0 && errno==EINTR)continue;
        if(sent<=0 || sent%sizeof(*events))return -1;
        off+=sent/sizeof(*events);
    }
    return 1;
}

static int thp_read_brightness(int bl_fd){
    if(bl_fd<0)return -1;
    char buf[24];
    ssize_t n=pread(bl_fd,buf,sizeof(buf)-1,0);
    if(n<=0)return -1;
    buf[n]=0;
    char *end=NULL;
    long val=strtol(buf,&end,10);
    if(end==buf || val<0)return -1;
    return val>1000000?1000000:(int)val;
}
static int thp_is_saturated(const struct thp_decoder *d){
    return d->calib_cnt==CALIB_FRAMES && d->active_slots>=8 && d->last_max_pos>2000;
}

#ifndef JINGHU_PACKET_ONLY
static void thp_stop(int rc){
    touch_health->state=-rc;
    _exit(rc);
}
static int thp_set_rate(int rate_fd){
    if(rate_fd<0)return -ENOENT;
    (void)lseek(rate_fd,0,SEEK_SET);
    ssize_t sent=write(rate_fd,"120Hz",5);
    if(sent==5)return 0;
    return sent<0?-errno:-EIO;
}
static int thp_enable(int rate_fd){
    // A successful sysfs write is only a request. Verify progress by frames.
    if(lseek(3,0,SEEK_SET)<0 || write(3,"1\n",2)!=2)return -1;
    touch_health->rate_rc=thp_set_rate(rate_fd);
    return 0;
}
static int thp_publish_tracked(int out,const struct thp_decoder *d,int ids[MAX_SLOTS]){
    int prev[MAX_SLOTS];
    memcpy(prev,ids,sizeof prev);
    int sent=thp_publish(out,d,ids);
    if(sent>0){
        unsigned downs=0,ups=0;
        for(int s=0;s<MAX_SLOTS;s++){
            if(prev[s]!=ids[s]){
                if(prev[s])ups++;
                if(ids[s])downs++;
            }
        }
        touch_health->reports++;
        if(downs)touch_health->downs+=downs;
        if(ups)touch_health->ups+=ups;
    }
    return sent;
}
static void thp_drain_ring(void){
    for(int i=0;i<THP_BUFFERS*2;i++){
        if(ioctl(0,_IO(0x54,4),0)<0)break;
    }
}
static int thp_rearm(int rate_fd,struct thp_decoder *d,int ids[MAX_SLOTS],int reason){
    thp_reset(d);
    if(thp_publish_tracked(1,d,ids)<0)thp_stop(4);
    touch_health->calib=0;
    touch_health->active_slots=0;
    touch_health->max_pos=0;
    touch_health->max_neg=0;
    touch_health->state=1;
    int rc=thp_enable(rate_fd);
    usleep(20000);
    thp_drain_ring();
    touch_health->rearm_reason=reason;
    touch_health->restarts++;
    return rc;
}
static void thp_stream(void){
    // Relocate away from stdin/out/err before closing inherited descriptors.
    int in=fcntl(touch_source,F_DUPFD_CLOEXEC,6);
    int out=fcntl(touch_dest,F_DUPFD_CLOEXEC,6);
    int mode=fcntl(touch_mode,F_DUPFD_CLOEXEC,6);
    int rate=touch_rate>=0?fcntl(touch_rate,F_DUPFD_CLOEXEC,6):-1;
    int bl=touch_bl>=0?fcntl(touch_bl,F_DUPFD_CLOEXEC,6):-1;
    if(in<0||out<0||mode<0||(touch_rate>=0&&rate<0)||(touch_bl>=0&&bl<0)||
       dup2(in,0)<0||dup2(out,1)<0||dup2(mode,3)<0||
       (rate>=0&&dup2(rate,4)<0)||(bl>=0&&dup2(bl,5)<0)||
       syscall(SYS_close_range,6u,~0u,0u) || prctl(PR_SET_DUMPABLE,0))thp_stop(1);
    close(2);
    if(rate<0)close(4);
    if(bl<0)close(5);
    int rate_fd=rate>=0?4:-1;
    int bl_fd=bl>=0?5:-1;
    static struct thp_decoder d;
    int ids[MAX_SLOTS]={0},idle=0,invalid=0,panel_off=0,need_rearm=0;
    unsigned sat_frames=0,sat_cooldown=0,bl_check=0;
    int16_t raw[THP_CELLS];
    struct pollfd p={.fd=0,.events=POLLPRI};
    thp_reset(&d);
    if(thp_enable(rate_fd))thp_stop(2);
    touch_health->state=1;
    for(;;){
        int ready=poll(&p,1,200);
        if(ready<0 && errno==EINTR)continue;
        if(ready<0 || (p.revents&(POLLERR|POLLHUP|POLLNVAL)))thp_stop(3);
        if(bl_fd>=0 && (!ready || panel_off || ++bl_check>=16)){
            bl_check=0;
            int bl_now=thp_read_brightness(bl_fd);
            if(bl_now==0){
                if(!panel_off){
                    panel_off=1;
                    need_rearm=1;
                    sat_frames=0;
                    memset(d.slots,0,sizeof d.slots);
                    d.active_slots=0;
                    if(thp_publish_tracked(1,&d,ids)<0)thp_stop(4);
                    touch_health->active_slots=0;
                    touch_health->state=3;
                }
            }else if(bl_now>0 && panel_off){
                panel_off=0;
                // Wait briefly after backlight unblank so goodix_resume_suspend
                // completes before re-issuing NO_SYNC rawdata + 120Hz.
                usleep(60000);
                if(thp_rearm(rate_fd,&d,ids,1)==0){
                    need_rearm=0;
                    idle=invalid=0;
                    sat_frames=0;
                    sat_cooldown=240;
                }
            }
        }
        if(panel_off){
            if(ready>0)thp_drain_ring();
            continue;
        }
        if(!ready){
            if(!idle){
                memset(d.slots,0,sizeof d.slots);
                d.active_slots=0;
                if(thp_publish_tracked(1,&d,ids)<0)thp_stop(4);
                touch_health->active_slots=0;
                touch_health->state=3;
                need_rearm=1;
            }
            if(++idle>=5){
                // Goodix resume/ESD does not reset enable_touch_raw back to 0.
                // Re-arm unconditionally if frames stall for 1s while panel is on.
                if(thp_rearm(rate_fd,&d,ids,2)==0){
                    need_rearm=0;
                    sat_frames=0;
                    sat_cooldown=240;
                }
                idle=1;
            }
            continue;
        }
        if(need_rearm){
            if(thp_rearm(rate_fd,&d,ids,2)==0){
                need_rearm=0;
                idle=invalid=0;
                sat_frames=0;
                sat_cooldown=240;
                continue;
            }
        }
        for(int i=0;i<THP_BUFFERS;i++){
            int slot=ioctl(0,_IO(0x54,4),0);
            if(slot<0){
                if(i==0 && errno!=EINTR){
                    // A persistent ABI error must not spin or hold a contact.
                    if(errno!=EPERM)thp_stop(6);
                    usleep(8000);
                }
                break;
            }
            if(slot>=THP_BUFFERS)thp_stop(5);
            if(thp_unpack(touch_ring+slot*THP_STRIDE,raw)){
                touch_health->invalid++;
                if(++invalid>=3){
                    thp_reset(&d);
                    if(thp_publish_tracked(1,&d,ids)<0)thp_stop(4);
                    touch_health->calib=0;
                    touch_health->active_slots=0;
                    touch_health->state=4;
                    invalid=0;
                }
                continue;
            }
            idle=invalid=0;
            thp_decode(&d,raw);
            touch_health->frames++;
            touch_health->calib=d.calib_cnt;
            touch_health->max_pos=d.last_max_pos;
            touch_health->max_neg=d.last_max_neg;
            touch_health->active_slots=d.active_slots;
            touch_health->state=d.calib_cnt==CALIB_FRAMES?2:1;
            if(sat_cooldown>0)sat_cooldown--;
            if(thp_is_saturated(&d)){
                if(++sat_frames>=60 && sat_cooldown==0){
                    thp_rearm(rate_fd,&d,ids,3);
                    sat_frames=0;
                    sat_cooldown=240;
                    break;
                }
            }else{
                sat_frames=0;
            }
            if(thp_publish_tracked(1,&d,ids)<0)thp_stop(4);
        }
    }
}
#endif
