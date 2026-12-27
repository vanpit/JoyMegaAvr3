#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>
#include <avr/eeprom.h>
#include <util/atomic.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include "version.h"

// MSX CONNECTOR

#define MSX_RIGHT PC2
#define MSX_RIGHT_DDR DDRC
#define MSX_RIGHT_PORT PORTC

#define MSX_LEFT PC3
#define MSX_LEFT_DDR DDRC
#define MSX_LEFT_PORT PORTC

#define MSX_DOWN PC4
#define MSX_DOWN_DDR DDRC
#define MSX_DOWN_PORT PORTC

#define MSX_UP PC5
#define MSX_UP_DDR DDRC
#define MSX_UP_PORT PORTC

#define MSX_TRG_1 PD1
#define MSX_TRG_1_PORT PORTD
#define MSX_TRG_1_DDR DDRD

#define MSX_TRG_2 PD2
#define MSX_TRG_2_PORT PORTD
#define MSX_TRG_2_DDR DDRD

#define MSX_OUT PD0
#define MSX_OUT_PORT PORTD
#define MSX_OUT_DDR DDRD
#define MSX_OUT_PIN PIND

#define MSX_C_MASK ((1 << MSX_RIGHT) | (1 << MSX_LEFT) | (1 << MSX_DOWN) | (1 << MSX_UP))
#define MSX_D_MASK ((1 << MSX_TRG_1) | (1 << MSX_TRG_2))

// JOYMEGA CONNECTOR

#define JOY_LEFT PB0
#define JOY_LEFT_DDR DDRB
#define JOY_LEFT_PORT PORTB
#define JOY_LEFT_PIN PINB

#define JOY_RIGHT PB1
#define JOY_RIGHT_DDR DDRB
#define JOY_RIGHT_PORT PORTB
#define JOY_RIGHT_PIN PINB

#define JOY_UP PD6
#define JOY_UP_DDR DDRD
#define JOY_UP_PORT PORTD
#define JOY_UP_PIN PIND

#define JOY_DOWN PD7
#define JOY_DOWN_DDR DDRD
#define JOY_DOWN_PORT PORTD
#define JOY_DOWN_PIN PIND

#define JOY_TRG1AB PB7
#define JOY_TRG1AB_DDR DDRB
#define JOY_TRG1AB_PORT PORTB
#define JOY_TRG1AB_PIN PINB

#define JOY_TRG2CSTART PB2
#define JOY_TRG2CSTART_DDR DDRB
#define JOY_TRG2CSTART_PORT PORTB
#define JOY_TRG2CSTART_PIN PINB

#define JOY_THSEL PD5
#define JOY_THSEL_DDR DDRD
#define JOY_THSEL_PORT PORTD

#define JOY_READ_PHASE_LENGTH_US 5
#define JOY_READ_SEQUENCE_INTERVAL_MS 4

// LEDS

#define LED_RED PC1
#define LED_RED_PORT PORTC
#define LED_RED_DDR DDRC

#define LED_BLUE PD3
#define LED_BLUE_PORT PORTD
#define LED_BLUE_DDR DDRD

// One byte carries directions in PC2..5 and the two trigger levels in bits 6..7.
// The producer never edits the buffer being clocked out.
enum Mode : uint8_t { OFF, MEGADRIVE, MOUSE };
enum : uint8_t { DX = 1, DY = 2, DZ = 4 };
struct Frame {
    uint8_t phase[8];
    uint8_t joystick;
};
static volatile Frame frames[2];
static volatile uint8_t published, phase, busy, consumed;
static volatile bool clocked;
static uint16_t silentTicks;
static constexpr uint16_t IDLE_TICKS = 700;  // 700 * 1.44 ms
static constexpr uint8_t MSX_OUT_SEQUENCE_TIMEOUT_CNTS = 45;
static Mode mode;
static uint8_t EEMEM settings_phased_state_mode;
static uint16_t storeDelay;
static constexpr uint8_t RELEASED = 0xfc;

static inline __attribute__((always_inline)) void drive(uint8_t v) {
    PORTD = (PORTD & ~MSX_D_MASK) | ((v >> 5) & MSX_D_MASK);
    PORTC = (PORTC & ~MSX_C_MASK) | (v & MSX_C_MASK);
}

// Normal compiler ISR saves SREG and r1 even if interrupted inside arithmetic.
// PCIF2 is cleared on vector entry. Never acknowledge a later edge in software.
ISR(PCINT2_vect) {
    const uint8_t level = PIND & 1;
    TCNT0 = 0;
    TIFR0 = _BV(OCF0A); // discard a timeout pending for the old interval
    const uint8_t old = phase;
    const bool continuing = busy && ((old ^ level) & 1);
    const uint8_t n = continuing ? ((old + 1) & 7) : level;
    drive(frames[published].phase[n]);
    phase = n;
    busy = 1;
    if (continuing) {
        clocked = true;
        if (n == 2) consumed |= DX;
        if (n == 4) consumed |= DY;
        if (n == 0) consumed |= DZ;
    }
    silentTicks = 0;
}

ISR(TIMER0_COMPA_vect) {
    if (PCIFR & _BV(PCIF2)) return;
    busy = 0;
    if (clocked && ++silentTicks >= IDLE_TICKS) clocked = false;
    const volatile Frame &f = frames[published];
    drive(clocked ? f.phase[PIND & 1] : f.joystick);
}

static void setup();
static void timer0_init();
static void timer1_init();
static void msx_out_interrupt_init();
static inline int8_t fast_jitter_soft();

struct Pad {
    bool up, down, left, right, a, b, c, start, x, y, z, select;
};
static inline void th(bool high) {
    if (high) PORTD |= _BV(JOY_THSEL);
    else PORTD &= ~_BV(JOY_THSEL);
    _delay_us(JOY_READ_PHASE_LENGTH_US);
}

static Pad samplePad() {
    Pad p = {};
    th(true);
    uint8_t b = ~PINB, d = ~PIND;
    p.up = d & _BV(JOY_UP);
    p.down = d & _BV(JOY_DOWN);
    p.left = b & _BV(JOY_LEFT);
    p.right = b & _BV(JOY_RIGHT);
    p.b = b & _BV(JOY_TRG1AB);
    p.c = b & _BV(JOY_TRG2CSTART);
    th(false);
    b = ~PINB;
    p.a = b & _BV(JOY_TRG1AB);
    p.start = b & _BV(JOY_TRG2CSTART);
    th(true); th(false); th(true); th(false);
    const bool six = !(PIND & 0xc0) && !(PINB & 3);
    th(true);
    if (six) {
        b = ~PINB;
        d = ~PIND;
        p.x = b & _BV(JOY_LEFT);
        p.select = b & _BV(JOY_RIGHT);
        p.z = d & _BV(JOY_UP);
        p.y = d & _BV(JOY_DOWN);
    }
    th(false);
    PORTD |= _BV(JOY_THSEL);
    return p;
}

struct Motion { int8_t x, y, z; }; // X/Y in tenths, Z in steps
static Motion sent, pending;
static uint8_t scrollAge;
static int8_t clamp(int value, int limit) {
    return value > limit ? limit : value < -limit ? -limit : value;
}
static void move(const Pad &p) {
    const int step = p.c ? 10 : 18;
    pending.x = clamp(pending.x + (p.left - p.right) * step, 100);
    pending.y = clamp(pending.y + (p.up - p.down) * step, 100);
    // 120 main-loop samples, approximately half a second.
    if (!(p.y || p.z)) scrollAge = 0;
    else {
        if (scrollAge < 120) ++scrollAge;
        if (scrollAge == 1 || scrollAge == 120)
            pending.z = clamp(pending.z + p.z - p.y, 3);
    }
}

static uint8_t xy(int8_t delta) {
    if (delta > -20 && delta < 20) return 0;
    // Keep the existing jitter after the dead zone. Convert signed first.
    return uint8_t((delta + 10 * fast_jitter_soft()) / 10);
}

static uint8_t directions(uint8_t nibble) {
    return ((nibble & 1) << 5) | ((nibble & 2) << 3)
         | ((nibble & 4) << 1) | ((nibble & 8) >> 1);
}
static uint8_t triggers(bool first, bool second) {
    return (first ? 0 : 0x40) | (second ? 0 : 0x80);
}
static uint8_t speedA, speedB, tick, blink;
static bool pressedX, pressedY, pressedMode, wasClocked;
static bool fire(uint8_t speed) {
    // Each period spans 64, 32 or 16 samples.
    return speed && !(tick & (64 >> speed));
}
static void controls(const Pad &p, bool active) {
    if (active) {
        speedA = speedB = 0;
        ++blink;
    } else {
        ++tick;
        blink = 0;
        if (wasClocked) pressedX = pressedY = pressedMode = true;
        if (p.x && !pressedX) speedA = (speedA + 1) & 3;
        if (p.y && !pressedY) speedB = (speedB + 1) & 3;
        if (p.z || p.a) speedA = 0;
        if (p.z || p.b || p.c) speedB = 0;
        if (p.select && !pressedMode) {
            mode = mode == MOUSE ? MEGADRIVE : mode == MEGADRIVE ? OFF : MOUSE;
            storeDelay = 480;
        }
        pressedX = p.x;
        pressedY = p.y;
        pressedMode = p.select;
    }
    wasClocked = active;
    const bool on = !active || (blink & 128);
    if (on && mode != MEGADRIVE && !(active && mode == OFF)) PORTC |= _BV(LED_RED);
    else PORTC &= ~_BV(LED_RED);
    if (on && mode != MOUSE && !(active && mode == OFF)) PORTD |= _BV(LED_BLUE);
    else PORTD &= ~_BV(LED_BLUE);
    if (storeDelay && !p.select && !--storeDelay)
        eeprom_update_byte(&settings_phased_state_mode, mode);
}

static void publish(const Pad &p, bool active) {
    if (busy) return; // pending input stays owned by the producer
    const uint8_t done = consumed;
    const uint8_t next = published ^ 1;
    volatile Frame &f = frames[next];
    const uint8_t dir = (p.up ? 0 : 32) | (p.down ? 0 : 16)
                      | (p.left ? 0 : 8) | (p.right ? 0 : 4);
    f.joystick = dir | triggers(p.a || p.start || fire(speedA), p.b || p.c || fire(speedB));
    Motion out = {};
    if (mode == MOUSE) {
        if (active) {
            const int limit = p.c ? 20 : 100;
            out.x = clamp(((done & DX) ? 0 : sent.x) + pending.x, limit);
            out.y = clamp(((done & DY) ? 0 : sent.y) + pending.y, limit);
            out.z = clamp(((done & DZ) ? 0 : sent.z) + pending.z, 3);
        }
        const uint8_t bytes[] = {
            xy(out.x), xy(out.y),
            uint8_t(16 | p.x | (p.start << 1) | (p.select << 2)),
            uint8_t(out.z <= 1 ? out.z : out.z + fast_jitter_soft())
        };
        const uint8_t t = triggers(p.a, p.b);
        for (uint8_t i = 0; i < 4; ++i) {
            f.phase[2*i+1] = directions(bytes[i] >> 4) | t;
            f.phase[(2*i+2)&7] = directions(bytes[i]) | t;
        }
    } else if (mode == MEGADRIVE) {
        const uint8_t bc = triggers(p.b,p.c), as = triggers(p.a,p.start);
        f.phase[0] = f.phase[2] = f.phase[4] = dir | bc;
        f.phase[1] = f.phase[3] = f.phase[7] = (dir & 0x30) | as;
        f.phase[5] = as;
        f.phase[6] = (p.z ? 0 : 32) | (p.y ? 0 : 16)
                   | (p.x ? 0 : 8) | (p.select ? 0 : 4) | bc;
    } else {
        for (uint8_t n = 0; n < 8; ++n) f.phase[n] = RELEASED;
    }
    bool committed = false;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (!busy && consumed == done && clocked == active) {
            published = next;
            consumed = 0;
            committed = true;
        }
    }
    if (committed) {
        sent = out;
        pending = {};
    }
}

// A standalone application build must not leave requests in EEPROM.
static const uint8_t versionTag[] PROGMEM = {'J','M','V','3',JM_BOARD,JM_MAJOR,JM_MINOR};
static void checkUpdateChord(const Pad &p) {
    static uint16_t held;
    if (!(p.up && p.a && p.start) || p.down || p.left || p.right) {
        held = 0;
        return;
    }
    if (++held != 500 || pgm_read_dword(0x7ffc) != JM_BOOT_MAGIC) return;
    eeprom_update_byte((uint8_t*)E2END, JM_REQUEST);
    eeprom_busy_wait();
    cli();
    wdt_enable(WDTO_15MS);
    for (;;) {}
}

int main() {
    asm volatile("" : : "r" (versionTag));
    setup();
    timer1_init();
    publish(Pad{}, false);
    timer0_init();
    msx_out_interrupt_init();
    sei();
    for (;;) {
        const Pad p = samplePad();
        checkUpdateChord(p);
        const bool active = clocked;
        controls(p, active);
        if (active && mode == MOUSE) move(p);
        else {
            pending = {};
            scrollAge = 0;
        }
        publish(p, active);
        _delay_ms(JOY_READ_SEQUENCE_INTERVAL_MS);
    }
}

void timer0_init(void)
{
    TCCR0A = 0;
    TCNT0 = 0;

    OCR0A = MSX_OUT_SEQUENCE_TIMEOUT_CNTS - 1;

    TCCR0A |= (1 << WGM01); // CTC
    TCCR0B |= (1 << CS02);  // prescaler 256, 1 tick = 32 us

    TIMSK0 |= (1 << OCIE0A);
}

void timer1_init(void)
{
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1 = 0;

    // Normal mode, prescaler /8
    // 8 MHz / 8 = 1 MHz, czyli 1 tick = 1 us
    TCCR1B |= (1 << CS11);
}

void msx_out_interrupt_init(void)
{
    // wczyść ewentualną flagę
    PCIFR = (1 << PCIF2);

    // włącz grupę PCINT[23:16]
    PCICR |= (1 << PCIE2);

    // włącz konkretny pin PCINT16
    PCMSK2 |= (1 << PCINT16);
}

void setup(void) {

    // CLOCK setup

    CLKPR = (1 << CLKPCE); // odblokowanie zmiany preskalera
    CLKPR = 0;             // dzielnik = 1, taktowanie 8 MHz

    // LED setup

    LED_RED_DDR |= (1 << LED_RED);   // LED_RED jako wyjście (czerwony)
    LED_RED_PORT |= (1 << LED_RED); // LED_RED jako WYSOKI (czerwony włączony)

    LED_BLUE_DDR |= (1 << LED_BLUE);   // LED_BLUE jako wyjście (niebieski)
    LED_BLUE_PORT |= (1 << LED_BLUE); // LED_BLUE jako WYSOKI (niebieski włączony)

    // MSX connector setup

    MSX_UP_DDR |= (1 << MSX_UP); // MSX UP jako wyjście
    MSX_UP_PORT |= (1 << MSX_UP); // MSX UP OUT jako WYSOKI

    MSX_DOWN_DDR |= (1 << MSX_DOWN); // MSX DOWN jako wyjście
    MSX_DOWN_PORT |= (1 << MSX_DOWN); // MSX DOWN OUT jako WYSOKI

    MSX_LEFT_DDR |= (1 << MSX_LEFT); // MSX LEFT jako wyjście
    MSX_LEFT_PORT |= (1 << MSX_LEFT); // MSX LEFT OUT jako WYSOKI

    MSX_RIGHT_DDR |= (1 << MSX_RIGHT); // MSX RIGHT jako wyjście
    MSX_RIGHT_PORT |= (1 << MSX_RIGHT); // MSX RIGHT OUT jako WYSOKI

    MSX_TRG_1_DDR |= (1 << MSX_TRG_1); // MSX TRG_1 jako wyjście
    MSX_TRG_1_PORT |= (1 << MSX_TRG_1); // MSX TRG_1 OUT jako WYSOKI

    MSX_TRG_2_DDR |= (1 << MSX_TRG_2); // MSX TRG_2 jako wyjście
    MSX_TRG_2_PORT |= (1 << MSX_TRG_2); // MSX TRG_2 OUT jako WYSOKI

    MSX_OUT_DDR &= ~(1 << MSX_OUT); // MSX OUT jako wejście
    MSX_OUT_PORT &= ~(1 << MSX_OUT); // MSX OUT bez podciągania

    // JOYMEGA connector setup

    JOY_LEFT_DDR &= ~(1 << JOY_LEFT); // JOY_LEFT jako wejście
    JOY_LEFT_PORT |= (1 << JOY_LEFT); // JOY_LEFT z podciąganiem
    
    JOY_RIGHT_DDR &= ~(1 << JOY_RIGHT); // JOY_RIGHT jako wejście
    JOY_RIGHT_PORT |= (1 << JOY_RIGHT); // JOY_RIGHT z podciąganiem
    
    JOY_UP_DDR &= ~(1 << JOY_UP); // JOY_UP jako wejście
    JOY_UP_PORT |= (1 << JOY_UP); // JOY_UP z podciąganiem
    
    JOY_DOWN_DDR &= ~(1 << JOY_DOWN); // JOY_DOWN jako wejście
    JOY_DOWN_PORT |= (1 << JOY_DOWN); // JOY_DOWN z podciąganiem
    
    JOY_TRG1AB_DDR &= ~(1 << JOY_TRG1AB); // JOY_TRG1AB jako wejście
    JOY_TRG1AB_PORT |= (1 << JOY_TRG1AB); // JOY_TRG1AB z podciąganiem
    
    JOY_TRG2CSTART_DDR &= ~(1 << JOY_TRG2CSTART); // JOY_TRG2CSTART jako wejście
    JOY_TRG2CSTART_PORT |= (1 << JOY_TRG2CSTART); // JOY_TRG2CSTART z podciąganiem
    
    JOY_THSEL_DDR |= (1 << JOY_THSEL); // JOY_THSEL jako wyjście
    JOY_THSEL_PORT |= (1 << JOY_THSEL); // JOY_THSEL jako WYSOKI

    // Load settings from EEPROM

    uint8_t phased_state_mode_loaded = eeprom_read_byte(&settings_phased_state_mode);

    mode = phased_state_mode_loaded <= MOUSE ? Mode(phased_state_mode_loaded) : MOUSE;
}

static inline int8_t fast_jitter_soft(void)
{
    uint8_t t = TCNT1L & 0x07;   // 0..7

    if (t < 6) return 0;         // 6/8 = 75%
    if (t == 6) return -1;       // 1/8 = 12.5%
    return 1;                    // 1/8 = 12.5%
}
