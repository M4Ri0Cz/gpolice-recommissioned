#include "audio_remaster.h"
#ifdef _WIN32
#include "windows_startup.h"
#endif
#include "../../shared/readonly_file.h"
#include "win32hle.h"
#include "host.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BANKS 8u
#define ROW_BYTES 32u
#define GP_AUDIO_MAX_INPUT (8u * 1024u * 1024u)
#define MAX_FRAMES (4u * 1024u * 1024u)

typedef struct {
    FILE *file;
    unsigned char *index;
    uint32_t count, body;
} SoundBank;

static SoundBank banks[BANKS];
static int banks_ready, active, trace;
static int use_remaster = 1;

static const gp_audio_observer *observer;
void gp_audio_remaster_observe(const gp_audio_observer *callbacks) {
    observer = callbacks;
}

void gp_audio_remaster_select(int enabled) {
    use_remaster = enabled;
}
static int reduce_scanner = 1;

void gp_audio_scanner_reduction(int enabled) {
    reduce_scanner = enabled;
}
static uint32_t crc_table[256];
static const int16_t levels[256] = {
#include "audio_levels.inc"
};
extern void sub_004A7E6C(void);

static uint32_t checksum(uint32_t previous, const unsigned char *p, size_t length) {
    uint32_t c=~previous;
    while(length--) c=(c>>8)^crc_table[(c^*p++)&255];
    return ~c;
}

static void close_banks(void) {
    banks_ready=active=0;
    for(unsigned i=0;i<BANKS;i++) {
        if(banks[i].file) fclose(banks[i].file);
        free(banks[i].index);
        banks[i]=(SoundBank){0};
    }
}

static int open_bank(SoundBank *b,const char *folder,unsigned number) {
    char path[PATH_MAX];
    int n=snprintf(path,sizeof path,"%s/../assets/audio/GP1Audio%u.bin",folder,number);
    if(n<0 || (size_t)n>=sizeof path) return 0;
    b->file=gp_readonly_stream(path);
    unsigned char header[20];
    if(!b->file || fread(header,1,sizeof header,b->file)!=sizeof header ||
       memcmp(header,"GPSND003",8)) return 0;
    b->count=gp_readonly_le32(header+8);
    if(!b->count || b->count>776) return 0;
    size_t bytes=b->count*ROW_BYTES;
    b->body=(uint32_t)(sizeof header+bytes);
    b->index=malloc(bytes);
    if(!b->index || fread(b->index,1,bytes,b->file)!=bytes ||
       checksum(0,b->index,bytes)!=gp_readonly_le32(header+12)) return 0;
    /* Sequential validation keeps the 32-bit process footprint bounded. */
    unsigned char chunk[32768];
    uint32_t digest=0;
    size_t read;
    uint64_t size=0;
    while((read=fread(chunk,1,sizeof chunk,b->file))!=0) {
        size+=read;
        if(size>128u*1024u*1024u) return 0;
        digest=checksum(digest,chunk,read);
    }
    if(ferror(b->file) || digest!=gp_readonly_le32(header+16)) return 0;
    for(unsigned i=0;i<b->count;i++) {
        const unsigned char *entry=b->index+i*ROW_BYTES;
        if(gp_readonly_le32(entry+4)%BANKS!=number) return 0;
        for(unsigned j=8;j<=20;j+=12) {
            uint32_t at=gp_readonly_le32(entry+j),frames=gp_readonly_le32(entry+j+4);
            if(!frames || frames>MAX_FRAMES || (uint64_t)at+frames>size) return 0;
        }
    }
    return 1;
}

void gp_audio_remaster_configure(const char *executable) {
    close_banks();
#ifdef _WIN32
    char *folder=gp_windows_resolve_existing_path(executable);
#else
    char *folder=realpath(executable,NULL);
#endif
    if(!folder) return;
    char *slash=strrchr(folder,'/');
#ifdef _WIN32
    char *back=strrchr(folder,'\\');if(back&&(!slash||back>slash))slash=back;
#endif
    if(!slash) { free(folder); return; }
    *slash=0;
    for(unsigned i=0;i<256;i++) {
        uint32_t c=i;
        for(unsigned bit=0;bit<8;bit++) c=(c>>1)^(0xedb88320u & (0u-(c&1u)));
        crc_table[i]=c;
    }
    unsigned count=0, opened=0;
    for(unsigned i=0;i<BANKS;i++) {
        if(!open_bank(&banks[i],folder,i)) break;
        count+=banks[i].count;
        opened++;
    }
    free(folder);
    if(count!=773 || opened!=BANKS) {
        close_banks();
        fprintf(stderr,"[audio-remaster] Complete take-three pack unavailable. Using original sound.\n");
        return;
    }
    trace=getenv("GP_AUDIO_REMASTER_TRACE")!=NULL;
    banks_ready=1;
    fprintf(stderr,"[audio-remaster] English take three ready: 776 sound entries.\n");
}

uint32_t gp_audio_remaster_rate(uint32_t requested) {
    /* A live mixer owns samples in its current rate. Switch pack and clock
     * together at the next OEM mixer initialization. */
    if (observer) observer->reset();
    active = banks_ready && use_remaster;
    uint32_t rate = active && requested == 22050 ? 44100 : requested;
    if (trace) fprintf(stderr, "[audio-remaster] Mixer %s %u Hz\n", active ? "remastered" : "original", rate);
    return rate;
}

static unsigned char original_wav_code(int value) {
    unsigned lo=0,hi=255;
    while(lo<hi) {
        unsigned mid=(lo+hi+1)/2;
        if(value>=levels[mid]) lo=mid; else hi=mid-1;
    }
    return (unsigned char)lo;
}

/* The English mission bank has two distinct pings. Its front-end namesake
 * has a different payload. Scale the linear waveform, before OEM panning,
 * pitch and SFX volume. Values are amplitude ratios in thousandths. */
static unsigned scanner_gain(uint32_t bytes, uint32_t crc) {
    if (bytes == 4116 && crc == 0x54b1c231u) return 158; /* RADAR, -16 dB */
    if (bytes == 4380 && crc == 0xb7bf8352u) return 188; /* RADAR2, -14.5 dB */
    return 1000;
}

static int scale_sample(int sample, unsigned gain) {
    return (sample * (int)gain + (sample >= 0 ? 500 : -500)) / 1000;
}

static void reduce_codes(unsigned char *codes, uint32_t frames, unsigned gain) {
    unsigned char curve[256];
    for (unsigned i = 0; i < 256; ++i) {
        int sample = scale_sample(levels[i], gain);
        unsigned lo = original_wav_code(sample);
        if (lo < 255 && sample - levels[lo] > levels[lo + 1] - sample) ++lo;
        curve[i] = (unsigned char)lo;
    }
    for (uint32_t i = 0; i < frames; ++i) codes[i] = curve[codes[i]];
}

/* Without the remaster the OEM loader expects a WAV. Keep its original
 * 8/16-bit conversion and sample-rate handling, and never edit archive data. */
static void *quiet_original(uint32_t guest) {
    unsigned char header[44];
    if (!guest || !hle_vm_read(guest, header, sizeof header) ||
        memcmp(header + 8, "WAVE", 4)) return NULL;
    uint32_t bytes = gp_readonly_le32(header + 40);
    if (bytes != 4072 && bytes != 4336) return NULL;
    unsigned char original[4380];
    if (!hle_vm_read(guest, original, bytes + 44)) return NULL;
    unsigned gain = scanner_gain(bytes + 44, checksum(0, original, bytes + 44));
    if (gain == 1000) return NULL;
    unsigned char *wav = hle_alloc(bytes + 44);
    if (!wav) hle_fatal("Insufficient game memory for scanner sound.");
    memcpy(wav, original, 44);
    for (uint32_t i = 44; i < bytes + 44; i += 2) {
        uint16_t value = (uint16_t)scale_sample(gp_readonly_sample(original + i), gain);
        wav[i] = (unsigned char)value;
        wav[i + 1] = (unsigned char)(value >> 8);
    }
    return wav;
}

static const unsigned char *find_sample(SoundBank *b,uint32_t size,uint32_t crc) {
    for(unsigned i=0;i<b->count;i++) {
        const unsigned char *entry=b->index+i*ROW_BYTES;
        if(gp_readonly_le32(entry)==size && gp_readonly_le32(entry+4)==crc) return entry;
    }
    return NULL;
}

static void put32(unsigned char *p,uint32_t x) {
    for(unsigned i=0;i<4;i++) p[i]=(unsigned char)(x>>(8*i));
}

/* The OEM loader copies SFXSTR before returning. Only this short-lived input
 * belongs to the adapter; the legacy engine owns its handle, voices and loops. */
static void *prepare(uint32_t guest,uint32_t rate) {
    unsigned char h[44];
    if(!guest || !hle_vm_read(guest,h,20)) return NULL;
    uint32_t offset,step,frames,original_rate;
    if(!memcmp(h,"SFXSTR",6)) {
        offset=20;step=1;frames=gp_readonly_le32(h+8);original_rate=gp_readonly_le32(h+12);
    } else {
        /* Accept the same fixed-offset mono PCM layout as the OEM loader. */
        if(!hle_vm_read(guest,h,sizeof h) || memcmp(h+8,"WAVE",4) ||
           gp_readonly_le16(h+22)!=1 || gp_readonly_le16(h+34)!=16) return NULL;
        offset=44;step=2;frames=gp_readonly_le32(h+40)/2;original_rate=gp_readonly_le32(h+24);
    }
    if(!frames || (original_rate!=11025 && original_rate!=22050) || frames>(GP_AUDIO_MAX_INPUT-offset)/step) return NULL;
    uint32_t size=offset+step*frames;
    unsigned char *original=malloc(size);
    if(!original) hle_fatal("Insufficient memory to restore an audio cue.");
    if(!hle_vm_read(guest,original,size)) { free(original); return NULL; }
    uint32_t crc=checksum(0,original,size);
    SoundBank *b=&banks[crc%BANKS];
    const unsigned char *entry=find_sample(b,size,crc);
    const uint32_t length=(uint32_t)(((uint64_t)frames*rate+original_rate-1)/original_rate);
    if(!length || length>MAX_FRAMES) { free(original); return NULL; }
    unsigned char *buffer=hle_alloc(20+length);
    if(!buffer) hle_fatal("Insufficient game memory to restore an audio cue.");
    unsigned char *codes=buffer+20;
    if(entry) {
        const unsigned char *part=entry+(rate==11025?20:8);
        if(gp_readonly_le32(part+4)!=length || fseek(b->file,b->body+(long)gp_readonly_le32(part),SEEK_SET) ||
           fread(codes,1,length,b->file)!=length)
            hle_fatal("Audio pack changed during playback. Restore assets/audio and relaunch.");
    }
    unsigned up=rate>=original_rate ? rate/original_rate : 1;
    unsigned down=rate<original_rate ? original_rate/rate : 1;
    for(unsigned i=0;i<length;i++) {
        unsigned position=(i/up)*down;
        const unsigned char *s=original+offset+position*step;
        if(entry) codes[i]^=step==1 ? s[0] : (s[1]^128u);
        else codes[i]=step==1 ? s[0] : original_wav_code(gp_readonly_sample(s));
    }
    free(original);
    if(entry) {
        const unsigned char *part=entry+(rate==11025?20:8);
        if(checksum(0,codes,length)!=gp_readonly_le32(part+8))
            hle_fatal("Restored audio does not match the packaged take. Restore assets/audio and relaunch.");
    }
    if(trace) fprintf(stderr,"[audio-remaster] %s source=%08x in=%uHz/%u out=%uHz/%u\n",
                       entry?"take3":"custom",crc,original_rate,frames,rate,length);
    unsigned gain = reduce_scanner ? scanner_gain(size, crc) : 1000;
    if (gain != 1000) reduce_codes(codes, length, gain);
    if(MEM16(0x8007F6)==8)
        for(unsigned i=0;i<length;i++) codes[i]=(unsigned char)((levels[codes[i]]+32768)/256);
    memcpy(buffer,"SFXSTR\0\0",8);
    put32(buffer+8,length);put32(buffer+12,rate);put32(buffer+16,65537);
    return buffer;
}

void gp_audio_remaster_load(void) {
    unsigned wave = observer ? observer->wave() : 0;
    uint32_t rate=MEM32(0x8007EC);
    if(!active || !MEM8(0x57E428) || (rate!=44100 && rate!=11025)) {
        void *wav = reduce_scanner && MEM8(0x57E428) ? quiet_original(g_eax) : NULL;
        if (wav) g_eax = hle_va(wav);
        sub_004A7E6C();
        if (observer) observer->loaded(wave, g_eax);
        if (wav) hle_free(wav);
        return;
    }
    void *first=prepare(g_eax,rate);
    void *second=MEM8(0x579854)==4 ? prepare(g_edx,rate) : NULL;
    if(first) g_eax=hle_va(first);
    if(first && MEM8(0x579854)==4 && g_edx) {
        /* The OEM stereo loader copies the primary length from each channel. */
        g_edx=second && gp_readonly_le32((unsigned char *)second+8)==
                         gp_readonly_le32((unsigned char *)first+8) ? hle_va(second) : 0;
    }
    sub_004A7E6C();
    if(first && g_eax<128) MEM16(0x579868+20*g_eax)=(uint16_t)rate;
    if (observer) observer->loaded(wave, g_eax);
    if(first) hle_free(first);
    if(second) hle_free(second);
}
