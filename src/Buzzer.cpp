#include <Arduino.h>
#include "Config.h"
#include "Buzzer.h"

// نغمة = تردد + مدة (تردد 0 = صمت)
struct Note {
    uint16_t freq;
    uint16_t duration;
};

#define LEN(a) (sizeof(a) / sizeof((a)[0]))

// ===== تعريف النغمات =====
static const Note SEQ_STARTUP[]   = {{800,120},{1200,120},{1800,200}};
static const Note SEQ_BUTTON[]    = {{1000,80}};
static const Note SEQ_LONG[]      = {{1500,400}};
static const Note SEQ_BOTH[]      = {{1000,100},{1500,150}};
static const Note SEQ_RELAY_ON[]  = {{1000,100},{1600,150}};
static const Note SEQ_RELAY_OFF[] = {{1600,100},{1000,150}};
static const Note SEQ_WIFI[]      = {{1200,100},{1600,100},{2000,200}};
static const Note SEQ_ERROR[]     = {{2200,100},{0,80},{2200,100},{0,80},{2200,100}};
static const Note SEQ_WARNING[]   = {{500,500}};

// ===== حالة المشغّل =====
static const Note* currentSeq = nullptr;
static uint8_t seqLength = 0;
static uint8_t seqIndex = 0;
static unsigned long noteEndTime = 0;
static bool playing = false;

static void playCurrentNote() {
    const Note& n = currentSeq[seqIndex];
    if (n.freq > 0) {
        tone(PIN_BUZZER, n.freq);
    } else {
        noTone(PIN_BUZZER);
    }
    noteEndTime = millis() + n.duration;
}

static void startSequence(const Note* seq, uint8_t length) {
    currentSeq = seq;
    seqLength = length;
    seqIndex = 0;
    playing = true;
    playCurrentNote();
}

void buzzerInit() {
    pinMode(PIN_BUZZER, OUTPUT);
    noTone(PIN_BUZZER);
}

// بتتنادي في كل loop: بتشوف لو النغمة الحالية خلصت وتبدأ اللي بعدها
void buzzerUpdate() {
    if (!playing) return;
    if (millis() < noteEndTime) return;

    seqIndex++;
    if (seqIndex >= seqLength) {
        noTone(PIN_BUZZER);
        playing = false;
    } else {
        playCurrentNote();
    }
}

void beepStartup()       { startSequence(SEQ_STARTUP,   LEN(SEQ_STARTUP)); }
void beepButton()        { startSequence(SEQ_BUTTON,    LEN(SEQ_BUTTON)); }
void beepLongPress()     { startSequence(SEQ_LONG,      LEN(SEQ_LONG)); }
void beepBothButtons()   { startSequence(SEQ_BOTH,      LEN(SEQ_BOTH)); }
void beepRelayOn()       { startSequence(SEQ_RELAY_ON,  LEN(SEQ_RELAY_ON)); }
void beepRelayOff()      { startSequence(SEQ_RELAY_OFF, LEN(SEQ_RELAY_OFF)); }
void beepWifiConnected() { startSequence(SEQ_WIFI,      LEN(SEQ_WIFI)); }
void beepError()         { startSequence(SEQ_ERROR,     LEN(SEQ_ERROR)); }
void beepWarning()       { startSequence(SEQ_WARNING,   LEN(SEQ_WARNING)); }