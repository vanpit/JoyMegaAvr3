// JoyMegaAvr3 resident loader. All addresses below are byte addresses.
#include <avr/boot.h>
#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <util/delay.h>
#include <string.h>
#include "../JoyMegaAvr3 - source/src/version.h"

#define PAGE 128
#define SIZE 0x2400
#define META 0x6c00
#define NONE 2
#define BASE(s) ((uint16_t)((s)+1)*SIZE)
#define DESC(s) (META + (s)*PAGE)
_Static_assert(SPM_PAGESIZE == PAGE && FLASHEND == 32767, "wrong target");

typedef struct __attribute__((packed)) {
    uint8_t magic[4], proto, board, major, minor;
    uint16_t length;
    uint32_t crc;
    uint16_t check;
} Header;
typedef struct __attribute__((packed)) {
    Header h;
    uint32_t generation;
    uint8_t slot;
    uint16_t check;
} Record;
_Static_assert(sizeof(Record)==23, "bad record layout");

static uint8_t page[PAGE], rx[3+PAGE+2], tx[18];
static Record current, candidate;
static uint8_t live, backup, session, next, loading, run;

void early(void) __attribute__((used,naked,section(".init3")));
void early(void) {
    MCUSR=0;
    wdt_disable();
}

static uint16_t ccitt(const void *src, uint8_t n) {
    const uint8_t *p=src;
    uint16_t c=0xffff;
    while(n--) {
        c^=(uint16_t)*p++ << 8;
        for(uint8_t b=8;b;b--) c=(c&0x8000)?(c<<1)^0x1021:c<<1;
    }
    return c;
}
static uint32_t imageCRC(uint16_t addr) {
    uint32_t c=0xffffffff;
    for(uint16_t i=0;i<SIZE;i++) {
        c^=pgm_read_byte(addr+i);
        for(uint8_t b=8;b;b--) c=(c&1)?(c>>1)^0xedb88320UL:c>>1;
    }
    return ~c;
}
static uint8_t valid(const Header *h) {
    return !memcmp(h->magic,"JM3!",4) && h->proto==JM_PROTOCOL &&
        h->board==JM_BOARD && h->length>=2 && h->length<=SIZE &&
        h->check==ccitt(h,14);
}
static uint8_t readRecord(uint8_t s, Record *r) {
    memcpy_P(r,(const void *)DESC(s),sizeof *r);
    return r->slot==s && r->check==ccitt(r,21) && valid(&r->h)
        && imageCRC(BASE(s))==r->h.crc;
}
static uint8_t save(uint16_t addr,const uint8_t *buf) {
    if(addr>=META+2*PAGE || (addr & (PAGE-1))) return 0;
    if(!memcmp_P(buf,(const void *)addr,PAGE)) return 1;
    eeprom_busy_wait();
    boot_page_erase(addr);
    boot_spm_busy_wait();
    for(uint8_t i=0;i<PAGE;i+=2)
        boot_page_fill(addr+i,buf[i]|((uint16_t)buf[i+1]<<8));
    boot_page_write(addr);
    boot_spm_busy_wait();
    boot_rww_enable();
    // avr-libc declares memcmp_P pure. SPM changes memory behind GCC's back.
    asm volatile("" ::: "memory");
    return !memcmp_P(buf,(const void *)addr,PAGE);
}
static uint8_t invalidate(uint8_t slot) {
    memset(page,0xff,PAGE);
    return save(DESC(slot),page);
}
// Rebuild the executable only from a committed, checked record.
static void recover(void) {
    uint8_t a=readRecord(0,&current), b=readRecord(1,&candidate);
    loading=0;
    backup=a && b;
    live=NONE;
    if(!a && !b) return;
    if(b && (!a || candidate.generation>current.generation)) current=candidate;
    for(uint16_t i=0;i<SIZE;i+=PAGE) {
        memcpy_P(page,(const void *)(BASE(current.slot)+i),PAGE);
        if(!save(i,page)) return;
    }
    if(imageCRC(0)==current.h.crc) live=current.slot;
}
enum {INFO=1,BEGIN,DATA,COMMIT,ROLLBACK,RUN};
enum {OK,CRCERR,FORMAT,ORDER,FLASHERR,NOIMAGE};
static uint8_t handle(void) {
    const uint8_t cmd=rx[0], index=rx[1], sid=rx[2];
    if(cmd!=DATA && index) return FORMAT;
    switch(cmd) {
    case INFO: return OK;
    case BEGIN:
        if(!valid((Header *)(rx+3))) return FORMAT;
        // A failed executable repair must never cause us to overwrite a good slot.
        if(live==NONE && (readRecord(0,&candidate)||readRecord(1,&candidate)))
            return FLASHERR;
        loading=backup=0;
        memcpy(&candidate.h,rx+3,sizeof(Header));
        candidate.generation=live==NONE?1:current.generation+1;
        if(!candidate.generation) return FORMAT;
        candidate.slot=live==0?1:0;
        if(!invalidate(candidate.slot)) return FLASHERR;
        session=sid;
        next=0;
        loading=1;
        return OK;
    case DATA:
        if(!loading || sid!=session || index>=SIZE/PAGE) return ORDER;
        if(index!=next) {
            if(index+1==next && !memcmp_P(rx+3,(const void *)(BASE(candidate.slot)+index*PAGE),PAGE))
                return OK;
            return ORDER;
        }
        if(!save(BASE(candidate.slot)+index*PAGE,rx+3)) return FLASHERR;
        ++next;
        return OK;
    case COMMIT:
        if(!loading || sid!=session || next!=SIZE/PAGE) return ORDER;
        loading=0;
        if(imageCRC(BASE(candidate.slot))!=candidate.h.crc) return CRCERR;
        candidate.check=ccitt(&candidate,21);
        memset(page,0xff,PAGE);
        memcpy(page,&candidate,sizeof candidate);
        if(!save(DESC(candidate.slot),page)) return FLASHERR;
        { uint8_t target=candidate.slot;
          recover();
          return live==target?OK:FLASHERR; }
    case ROLLBACK:
        if(live==NONE || !backup || !readRecord(live^1,&candidate)) return NOIMAGE;
        if(!invalidate(live)) return FLASHERR;
        recover();
        return live==NONE?FLASHERR:OK;
    case RUN:
        if(live==NONE) return NOIMAGE;
        run=1;
        return OK;
    default: return FORMAT;
    }
}

// MSX pin 8 is the sole host-to-device line. Idle low, high time carries data.
static uint16_t waitLevel(uint8_t level) {
    TCNT1=0;
    while((PIND&1)!=level) if(TCNT1>50000) return 0;
    return TCNT1+1;
}
static uint16_t pulse(void) {
    if(!waitLevel(1)) return 0;
    return waitLevel(0);
}
static void nibble(uint8_t a) {
    PORTC=(PORTC&2) | ((a&1)<<5) | ((a&2)<<3) | ((a&4)<<1) | ((a&8)>>1);
}
static void exchange(void) {
    static uint8_t idle;
    uint16_t t=pulse();
    if(!t && ++idle==5) {
        idle=0;
        PORTC^=2;
        PORTD^=8;
    }
    if(t<400 || t>1200) return;
    uint16_t lo=pulse(), hi=pulse();
    if(lo<20 || lo>80 || hi<85 || hi>210 || hi<2*lo) return;
    uint8_t n=5;
    for(uint8_t i=0;i<n;i++) {
        uint8_t v=0;
        for(uint8_t b=8;b;b--) {
            t=pulse();
            if(t<lo/2 || t>hi+hi/2) return;
            v=(v<<1)|(t>(lo+hi)/2);
        }
        rx[i]=v;
        if(!i) {
            if(v==BEGIN) n+=sizeof(Header);
            if(v==DATA) n+=PAGE;
        }
    }
    run=0;
    tx[7]=ccitt(rx,n-2)==(rx[n-2]|((uint16_t)rx[n-1]<<8))?handle():CRCERR;
    tx[0]='J'; tx[1]='M'; tx[2]=JM_PROTOCOL; tx[3]=JM_BOARD;
    memcpy(tx+4,rx,3);
    memset(tx+8,0,6);
    if(live!=NONE) {
        tx[8]=current.h.major; tx[9]=current.h.minor;
        memcpy(tx+10,&current.h.crc,4);
    }
    tx[14]=live!=NONE;
    tx[15]=backup;
    uint16_t c=ccitt(tx,16);
    tx[16]=c; tx[17]=c>>8;
    nibble(10);
    for(uint8_t i=0;i<36;i++) {
        if(!waitLevel(1)) {run=0;break;}
        uint8_t x=tx[i/2];
        nibble((i&1)?x:x>>4);
        if(!waitLevel(0)) {run=0;break;}
    }
    nibble(15);
}
int main(void) {
    CLKPR=_BV(CLKPCE);
    CLKPR=0;
    PORTB=0x84;
    PORTD=0x48;
    DDRD=0x28; // TH low, blue LED on
    TCCR1B=_BV(CS11);
    uint8_t stay=eeprom_read_byte((uint8_t *)E2END)==JM_REQUEST;
    if(stay) {
        eeprom_update_byte((uint8_t *)E2END,0xff);
        eeprom_busy_wait();
    }
    _delay_ms(15);
    uint8_t chord=1;
    for(uint8_t i=0;i<20;i++) {
        if((PINB&0x84)||(PIND&0x40)) chord=0;
        _delay_ms(1);
    }
    PORTD|=0x20;
    recover();
    if(stay || chord || live==NONE) {
        nibble(15);
        DDRC=0x3e;
        do exchange(); while(!run);
        _delay_ms(10);
    }
    TCCR1B=0;
    DDRC=DDRD=PORTB=PORTC=PORTD=0;
    asm volatile("jmp 0");
    __builtin_unreachable();
}
