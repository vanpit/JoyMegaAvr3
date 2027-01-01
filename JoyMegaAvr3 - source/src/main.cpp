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
enum FrameKind : uint8_t { PAD_DATA, MOUSE_DATA, FF_PAIR };
static constexpr uint8_t FF_LIMIT = 12;
static volatile uint8_t ffStreak;
struct Frame {
    uint8_t phase[8];
    uint8_t joystick;
    FrameKind kind;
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
static volatile uint8_t firing; // same trigger bits as Frame::joystick
static constexpr uint16_t HALF_PERIOD_US = 41667; // Timer1, 1 MHz / (2 * 12 Hz)
static constexpr uint8_t HOLD_HALVES = 6;         // 250 ms
struct Autofire {
    enum State : uint8_t { Idle, Pressed, Latched, Stopping };
    State state;
    volatile uint8_t remaining;
    bool releasing, shortTap;
};
static Autofire fireA, fireB;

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
    volatile Frame &f = frames[published];
    drive(f.phase[n]);
    phase = n;
    busy = 1;
    if (continuing) {
        clocked = true;
        if (!(n & 1) && n != 6 && f.kind != PAD_DATA) {
            // Retire each byte only after driving its low nibble. A second
            // read before publication must not replay mouse motion.
            f.phase[n] &= ~MSX_C_MASK;
            f.phase[(n-1)&7] &= ~MSX_C_MASK;
            if (n == 2) {
                if (consumed & DX) f.kind = MOUSE_DATA;
                consumed |= DX;
            } else if (n == 4) {
                if (f.kind != FF_PAIR) ffStreak = 0;
                else if (ffStreak < FF_LIMIT) ++ffStreak;
                f.kind = MOUSE_DATA;
                consumed |= DY;
            } else consumed |= DZ;
        }
    }
    silentTicks = 0;
}

ISR(TIMER0_COMPA_vect) {
    if (PCIFR & _BV(PCIF2)) return;
    busy = 0;
    if (clocked && ++silentTicks >= IDLE_TICKS) clocked = false;
    const volatile Frame &f = frames[published];
    drive(clocked ? f.phase[PIND & 1] : (f.joystick & ~firing));
}

// Schedule from the last compare, not from ISR entry. Timer1 runs freely
// through wraparound and also provides the mouse time base.
static inline void fireEdge(Autofire &channel, uint8_t mask) {
    if (channel.remaining) --channel.remaining;
    firing ^= mask;
    if (!busy && !clocked) drive(frames[published].joystick & ~firing);
}
ISR(TIMER1_COMPA_vect) {
    OCR1A += HALF_PERIOD_US;
    fireEdge(fireA, 0x40);
}
ISR(TIMER1_COMPB_vect) {
    OCR1B += HALF_PERIOD_US;
    fireEdge(fireB, 0x80);
}

static void setup();
static void timer0_init();
static void timer1_init();
static void msx_out_interrupt_init();

struct Pad {
    bool up, down, left, right, a, b, c, start, x, y, z, select, six;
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
    p.six = !(PIND & 0xc0) && !(PINB & 3);
    th(true);
    if (p.six) {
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

struct Motion { int8_t x, y, z; }; // whole steps waiting for the host
static Motion sent, pending;
struct Cursor {
    uint16_t age, fracX, fracY;
    int8_t x, y;
    bool slow;
};
static Cursor cursor;
static uint8_t scrollAge;
static int8_t clamp(int value, int limit) {
    return value > limit ? limit : value < -limit ? -limit : value;
}
static constexpr uint16_t NORMAL_DELAY = 18;  // 60 ms at 300 Hz
static constexpr uint16_t SLOW_DELAY = 60;    // 200 ms
static constexpr uint16_t FULL_SPEED = 276;   // 920 ms

// At 300 Hz, speed in tenths of a step/s gives 1/3000 step per tick.
// Integrate each linear segment using its speed at the tick midpoint.
template<uint16_t start, uint16_t end, uint16_t from, uint16_t to>
static uint16_t ramp(uint16_t tick) {
    constexpr uint16_t duration = end - start;
    return from + (uint32_t(to-from) * (2*(tick-start)+1) + duration) / (2*duration);
}
static uint16_t speed(uint16_t tick, bool slow) {
    if (slow) return tick < SLOW_DELAY ? 0 : 200;
    if (tick < NORMAL_DELAY) return 0;
    if (tick < 66) return ramp<NORMAL_DELAY, 66, 400, 1000>(tick);
    if (tick < 186) return ramp<66, 186, 1000, 3600>(tick);
    if (tick < FULL_SPEED) return ramp<186, FULL_SPEED, 3600, 4800>(tick);
    return 4800;
}

static void advance(int8_t dir, int8_t old, uint16_t amount,
                    uint16_t &fraction, int8_t &steps) {
    if (dir != old) {
        fraction = 0;
        steps = clamp(steps + dir, 31);
    } else if (dir) {
        fraction += amount;
        while (fraction >= 3000) {
            fraction -= 3000;
            steps = clamp(steps + dir, 31);
        }
    }
}

static void move(const Pad &p) {
    const int8_t x = p.left - p.right, y = p.up - p.down;
    Cursor &c = cursor;
    const bool start = !(x && x == c.x) && !(y && y == c.y);
    const bool reverse = (x && x == -c.x) || (y && y == -c.y);
    uint16_t amount = 0;
    if (start || reverse || p.c != c.slow) {
        c.age = start || reverse ? 0 : (p.c ? SLOW_DELAY : NORMAL_DELAY);
        c.fracX = c.fracY = 0;
    } else {
        amount = speed(c.age, p.c);
        if (c.age < FULL_SPEED) ++c.age;
        if (x && y) amount = (amount * 707UL + 500) / 1000;
    }
    advance(x, c.x, amount, c.fracX, pending.x);
    advance(y, c.y, amount, c.fracY, pending.y);
    c.x = x;
    c.y = y;
    c.slow = p.c;
    // Repeat after half a second.
    if (!(p.y || p.z)) scrollAge = 0;
    else {
        if (scrollAge < 151) ++scrollAge;
        if (scrollAge == 1 || scrollAge == 151)
            pending.z = clamp(pending.z + p.z - p.y, 3);
    }
}

static uint8_t directions(uint8_t nibble) {
    return ((nibble & 1) << 5) | ((nibble & 2) << 3)
         | ((nibble & 4) << 1) | ((nibble & 8) >> 1);
}
static uint8_t triggers(bool first, bool second) {
    return (first ? 0 : 0x40) | (second ? 0 : 0x80);
}
static uint8_t blink;
static bool wasClocked;

// Only local toggles are filtered. Keep the host packets and update chord raw.
struct ToggleKey {
    uint8_t samples;
    bool armed;
    bool read(bool down, bool cancel) {
        if (cancel) {
            armed = false;
            samples = 0;
        } else if (down == armed) {
            if (samples < 3) ++samples;
            if (samples == 3) {
                if (armed) return true;
                armed = true;
                samples = 0;
            }
        } else samples = 0;
        return false;
    }
};
static ToggleKey keyX, keyY, keyMode;

static bool startupGuard() {
    // Timer1 runs at 1 MHz. Each loop samples it well within one wrap.
    static uint16_t last;
    static uint32_t elapsed;
    if (elapsed < 500000UL) {
        const uint16_t now = TCNT1;
        elapsed += uint16_t(now - last);
        last = now;
    }
    return elapsed < 500000UL;
}

template<uint8_t mask, uint8_t irq, uint8_t flag>
static void controlFire(Autofire &ch, bool down, bool cancel) {
    // Cancel takes precedence, even if the fire key stays down afterwards.
    if (cancel) {
        ch.state = Autofire::Idle;
        ch.releasing = false;
    } else if (down) {
        ch.releasing = false;
        if (ch.state == Autofire::Idle) {
            ch.state = Autofire::Pressed;
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
                ch.remaining = HOLD_HALVES;
                const uint16_t edge = TCNT1 + HALF_PERIOD_US;
                if (mask == 0x40) OCR1A = edge;
                else OCR1B = edge;
                TIFR1 = flag;
                firing |= mask;
                TIMSK1 |= irq;
                if (!busy && !clocked) PORTD &= ~((mask >> 5) & MSX_D_MASK);
            }
        } else if (ch.state == Autofire::Latched) {
            ch.state = Autofire::Stopping;
        }
        return;
    } else {
        if (ch.state == Autofire::Idle || ch.state == Autofire::Latched) return;
        // Confirm release twice, but classify the gesture at the first sample.
        if (!ch.releasing) {
            ch.shortTap = ch.remaining != 0;
            ch.releasing = true;
            return;
        }
        ch.releasing = false;
        if (ch.state == Autofire::Pressed && ch.shortTap) {
            ch.state = Autofire::Latched;
            return;
        }
        ch.state = Autofire::Idle;
    }
    if (TIMSK1 & irq) {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
            TIMSK1 &= ~irq;
            firing &= ~mask;
        }
    }
}
static void controls(const Pad &p, bool active) {
    static uint8_t missing;
    if (p.six) missing = 0;
    else if (missing < 12) ++missing;
    const bool guard = startupGuard() || active || wasClocked;
    const bool reset = guard || p.z || missing == 12;
    const bool cancelA = reset || p.a, cancelB = reset || p.b || p.c;
    // Once pressed, let controlFire debounce release (including a one-scan gap).
    const bool x = keyX.read(p.x, !p.six || cancelA) ||
        (p.x && (fireA.state == Autofire::Pressed || fireA.state == Autofire::Stopping));
    const bool y = keyY.read(p.y, !p.six || cancelB) ||
        (p.y && (fireB.state == Autofire::Pressed || fireB.state == Autofire::Stopping));
    // A missing ID is not a release. Stop a held gesture instead of
    // converting a link interruption into a latched burst.
    controlFire<0x40, _BV(OCIE1A), _BV(OCF1A)>(fireA, x,
        cancelA || (!p.six && fireA.state != Autofire::Latched));
    controlFire<0x80, _BV(OCIE1B), _BV(OCF1B)>(fireB, y,
        cancelB || (!p.six && fireB.state != Autofire::Latched));
    const bool change = keyMode.read(p.select, guard || !p.six);
    if (active) {
        ++blink;
    } else {
        blink = 0;
        if (change) {
            keyMode = {};
            mode = mode == MOUSE ? MEGADRIVE : mode == MEGADRIVE ? OFF : MOUSE;
            storeDelay = 480;
        }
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
    f.joystick = dir | triggers(p.a || p.start, p.b || p.c);
    Motion out = {};
    bool defer = false;
    f.kind = PAD_DATA;
    if (mode == MOUSE) {
        if (active) {
            out.x = clamp(((done & DX) ? 0 : sent.x) + pending.x, 31);
            out.y = clamp(((done & DY) ? 0 : sent.y) + pending.y, 31);
            out.z = clamp(((done & DZ) ? 0 : sent.z) + pending.z, 3);
        }
        // SymbOS 4 interprets 16 consecutive FF FF pairs as a disconnect.
        // Keep the displacement until the host actually clocks a different pair.
        if (out.x == -1 && out.y == -1 && ffStreak >= FF_LIMIT) {
            out.x = out.y = 0;
            defer = true;
        }
        f.kind = out.x == -1 && out.y == -1 ? FF_PAIR : MOUSE_DATA;
        const uint8_t bytes[] = {
            uint8_t(out.x), uint8_t(out.y),
            uint8_t(16 | p.x | (p.start << 1) | (p.select << 2)),
            uint8_t(out.z)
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
        if (defer) pending.x = pending.y = -1;
    }
}

// A standalone application build must not leave requests in EEPROM.
static const uint8_t versionTag[] PROGMEM = {'J','M','V','3',JM_BOARD,JM_MAJOR,JM_MINOR};
static void checkUpdateChord(const Pad &p, bool mouse) {
    static uint16_t held;
    if (!(p.up && p.a && p.start) || p.down || p.left || p.right) {
        held = 0;
        return;
    }
    held += mouse ? 5 : 6; // nominal units of 2/3 ms
    if (held < 3000 || pgm_read_dword(0x7ffc) != JM_BOOT_MAGIC) return;
    eeprom_update_byte((uint8_t*)E2END, JM_REQUEST);
    eeprom_busy_wait();
    cli();
    wdt_enable(WDTO_15MS);
    for (;;) {}
}

// Called once, with interrupts disabled. No host edge or pad state from
// this interval may become a transaction, gesture or update request.
static void stabilize() {
    for (uint8_t i = 0; i < 10; ++i) {
        PORTC |= _BV(LED_RED);
        PORTD |= _BV(LED_BLUE);
        _delay_ms(100);
        PORTC &= ~_BV(LED_RED);
        PORTD &= ~_BV(LED_BLUE);
        _delay_ms(100);
    }

    TIMSK1 = 0;
    fireA = {};
    fireB = {};
    firing = 0;
    keyX = keyY = keyMode = {};
    published = phase = busy = consumed = ffStreak = 0;
    clocked = false;
    silentTicks = 0;
    for (volatile Frame &f : frames) {
        for (volatile uint8_t &v : f.phase) v = RELEASED;
        f.joystick = RELEASED;
        f.kind = PAD_DATA;
    }

    // Exercise the full receiver handshake for 50 ms without forwarding
    // these samples. Timer1 also starts the existing 500 ms toggle guard.
    timer1_init();
    for (uint8_t i = 0; i < 12; ++i) {
        (void)samplePad();
        _delay_ms(JOY_READ_SEQUENCE_INTERVAL_MS);
    }
    while (TCNT1 < 50000U) {}
}

int main() {
    asm volatile("" : : "r" (versionTag));
    setup();
    stabilize();
    publish(Pad{}, false);
    timer0_init();
    msx_out_interrupt_init();
    sei();
    uint16_t deadline = 0;
    uint8_t thirds = 0;
    bool timed = false;
    for (;;) {
        const Pad p = samplePad();
        const bool active = clocked;
        const bool mouse = active && mode == MOUSE;
        checkUpdateChord(p, mouse);
        controls(p, active);
        if (mouse) {
            // Autofire compare interrupts are off. Keep the 300 Hz schedule
            // across Timer1 wraps: six samples at 50 Hz, five at 60 Hz.
            if (!timed) deadline = TCNT1;
            move(p);
        }
        else {
            pending = {};
            cursor = {};
            scrollAge = 0;
        }
        publish(p, active);
        timed = mouse;
        if (mouse) {
            deadline += 3333;
            if (++thirds == 3) { ++deadline; thirds = 0; }
            if (int16_t(TCNT1 - deadline) >= 0) deadline = TCNT1 + 3333;
            while (int16_t(TCNT1 - deadline) < 0) {}
        } else _delay_ms(JOY_READ_SEQUENCE_INTERVAL_MS);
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

    // Preload active-low outputs and TH before enabling drivers. A DDR-first
    // write would briefly simulate a press or a falling edge on TH.
    PORTC |= MSX_C_MASK | _BV(LED_RED);
    PORTD |= MSX_D_MASK | _BV(LED_BLUE) | _BV(JOY_THSEL);
    DDRC |= MSX_C_MASK | _BV(LED_RED);
    DDRD |= MSX_D_MASK | _BV(LED_BLUE) | _BV(JOY_THSEL);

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
    
    // Load settings from EEPROM

    uint8_t phased_state_mode_loaded = eeprom_read_byte(&settings_phased_state_mode);

    mode = phased_state_mode_loaded <= MOUSE ? Mode(phased_state_mode_loaded) : MOUSE;
}
