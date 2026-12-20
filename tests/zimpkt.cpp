/* zimpkt: Zimodem's own packet code (zcommand.ino: sendNextPacket,
   packetOut, reSendLastPacket, headerOut, doLastPacket, CRC8, doMaskOuts),
   compiled for the PC unchanged, so that tests/zimreal.py --realpkt answers
   the X16's XONs and ATLs with the firmware's bytes, not with a Python
   model of them (DECISIONS V1070). tests/zimpkt.py copies those functions
   out of the firmware's source (veranda-zimodem's zimodem/zcommand.ino)
   into the generated file this one includes, and builds the library.

   What is here is only what those functions touch, standing in for the
   rest of the firmware: the serial output (ZSerial: its 4 KB buffer's room
   given by zimreal.py at each call, the bytes made taken back by it), the
   connections (WiFiClientNode: available, read, isConnected from
   zimreal.py's own connections through callbacks; the packet numbers and
   the last packets kept here, as the firmware keeps them), and ZCommand's
   members they use. Built as INCLUDE_CMDRX16 (veranda-zimodem's build.sh).

   MIT licence (see LICENSE); the generated part is Zimodem's (Apache 2.0,
   Copyright 2016-2026 Bo Zimmerman). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <string>
#include "zimpkt_gen.h"

typedef uint8_t byte;
#define null NULL
#define INCLUDE_CMDRX16 1

class String {
  public:
    std::string s;
    String(const char *c = "") : s(c) {}
    const char *c_str() const { return s.c_str(); }
    unsigned length() const { return (unsigned)s.size(); }
    String &operator+=(char c) { s += c; return *this; }
    String &operator+=(const String &o) { s += o.s; return *this; }
    char operator[](unsigned i) const { return s[i]; }
};

enum FlowControlType { FCT_RTSCTS = 0, FCT_NORMAL = 1, FCT_AUTOOFF = 2, FCT_MANUAL = 3, FCT_DISABLED = 4, FCT_INVALID = 5 };
enum BinType { BTYPE_NORMAL = 0, BTYPE_HEX = 1, BTYPE_DEC = 2, BTYPE_NORMAL_NOCHK = 3, BTYPE_NORMAL_PLUS = 4,
               BTYPE_HEX_PLUS = 5, BTYPE_DEC_PLUS = 6, BTYPE_INVALID = 7 };
enum ZResult { ZOK, ZERROR, ZCONNECT, ZNOCARRIER, ZNOANSWER, ZIGNORE, ZIGNORE_SPECIAL, ZERROR_SPECIAL };
enum { OPMODE_NONE = 0 };

/* zimreal.py's side */
typedef int (*avail_fn)(int id);
typedef int (*read_fn)(int id, uint8_t *b, int n);
typedef int (*conn_fn)(int id);
typedef int (*drain_fn)(uint8_t *b, int cap);
static avail_fn cb_avail;
static read_fn cb_read;
static conn_fn cb_conn;
static drain_fn cb_drain;

static std::string out;         /* the bytes made since zimreal.py last took them */
static int room0;               /* TBUF's room when the call began */
static long drains, deques, nulls;

static void logSocketIn(const uint8_t c) {}
static void logSocketIn(const uint8_t *c, int n) {}
static void logSerialIn(uint8_t c) {}
static void logPrintf(const char *f, ...) {}
#define preEOLN(...)
static int checkOpenConnections() { return 0; }
static void delay(int ms) {}
static void yield() {}
static void hwSerialFlush() {}
/* (packetOut's wait for room: the line took a byte meanwhile) */
static void serialOutDeque() { ++deques; ++room0; }
static char hexbuf[3];
static char *TOHEX(int a)
{
    snprintf(hexbuf, sizeof hexbuf, "%02x", a & 255);
    return hexbuf;
}
static bool ascToPet(char *c, void *conn) { return true; }

class ZSerial {
  public:
    FlowControlType fct = FCT_RTSCTS;
    bool xonState = true;
    int availableForWrite() { return room0 - (int)out.size(); }
    bool isSerialOut()
    {
        switch (fct) {
        case FCT_NORMAL: case FCT_AUTOOFF: case FCT_MANUAL: return xonState;
        default: return true;
        }
    }
    FlowControlType getFlowControlType() { return fct; }
    void setFlowControlType(FlowControlType t) { fct = t; }
    void setXON(bool x) { xonState = x; }
    void prints(const char *s) { out += s; }
    void prints(const String &s) { out += s.s; }
    void printb(uint8_t c) { out += (char)c; }
    size_t write(uint8_t c) { out += (char)c; return 1; }
    void printi(int i) { char b[12]; snprintf(b, sizeof b, "%d", i); out += b; }
    void printf(const char *f, ...)
    {
        char b[256];
        va_list a;
        va_start(a, f);
        vsnprintf(b, sizeof b, f, a);
        va_end(a);
        out += b;
    }
    void flush() {}
    /* serout.ino's drainForXonXoff: what the X16 has sent is read and
       dropped (zimreal.py's pending input), XON_STATE as the firmware sets it */
    char drainForXonXoff()
    {
        uint8_t b[4096];
        char ch = 0;
        int n = cb_drain(b, sizeof b);
        ++drains;
        for (int i = 0; i < n; ++i) {
            ch = (char)b[i];
            if (ch == 3)
                break;
            if (fct == FCT_NORMAL) {
                if (!xonState && ch == 17)
                    xonState = true;
                else if (xonState && ch == 19)
                    xonState = false;
            } else if (fct == FCT_AUTOOFF || fct == FCT_MANUAL) {
                if (!xonState && ch == 17)
                    xonState = true;
                else
                    xonState = false;
            }
        }
        return ch;
    }
};
static ZSerial serial;

#define PACKET_BUF_SIZE 256
struct Packet {
    uint8_t num = 0;
    uint16_t len = 0;
    uint8_t buf[PACKET_BUF_SIZE] = {0};
};

class WiFiClientNode {
  public:
    int id = 0;
    bool wasConnected = true;
    bool serverClient = false;
    int flagsBitmap = 0;
    char *delimiters;
    char *maskOuts;
    char *stateMachine;
    char *machineState;
    String machineQue = "";
    uint8_t nextPacketNum = 1;
    uint8_t blankPackets = 0;
    struct Packet lastPacket[3];
    WiFiClientNode *next = null;
    WiFiClientNode()
    {
        delimiters = strdup("");
        maskOuts = strdup("");
        stateMachine = strdup("");
        machineState = stateMachine;
    }
    ~WiFiClientNode() { free(delimiters); free(maskOuts); free(stateMachine); }
    int available() { return cb_avail(id); }
    int read() { uint8_t b; return cb_read(id, &b, 1) == 1 ? b : -1; }
    int read(uint8_t *b, size_t n) { return cb_read(id, b, (int)n); }
    bool isAnswered() { return true; }
    bool isConnected() { return cb_conn(id) != 0; }
    /* (non-virtual in the firmware: called on a null node it reads near
       address 0, which on the ESP32 is a LoadProhibited panic: counted) */
    bool isPETSCII() { if (this == null) { ++nulls; return false; } return false; }
};
static WiFiClientNode *conns = null;

class ZCommand {
  public:
    bool packetXOn = false;
    int altOpMode = OPMODE_NONE;
    char hbuf[256];
    BinType binType = BTYPE_NORMAL;
    int packetSize = 127;
    int lastPacketId = -1;
    bool suppressResponses = false;
    bool numericResponses = false;
    bool longResponses = true;
    bool autoStreamMode = false;
    String EOLN = "\r\n";
    char *delimiters;
    char *maskOuts;
    char *stateMachine;
    char *machineState;
    String machineQue = "";
    WiFiClientNode *current = null, *nextConn = null;
    ZCommand() { delimiters = strdup(""); maskOuts = strdup(""); stateMachine = strdup(""); machineState = stateMachine; }
    byte CRC8(const byte *data, byte len);
    void headerOut(const int channel, const int num, const int sz, const int crc8);
    void packetOut(ZP_PKT_ID id, uint8_t *buf, uint16_t bufLen, uint8_t num);
    void reSendLastPacket(WiFiClientNode *conn, uint8_t which);
    void sendNextPacket();
    ZResult doLastPacket(int vval, uint8_t *vbuf, int vlen, bool isNumber);
    uint8_t *doMaskOuts(uint8_t *buf, uint16_t *bufLen, char *maskOuts);
    /* (no state machines: Veranda's &M&D and no ATS... for them; the
       firmware's own returns buf unchanged then) */
    uint8_t *doStateMachine(uint8_t *buf, uint16_t *bufLen, char **machineState, String *machineQue, char *stateMachine)
    {
        if ((stateMachine != NULL) && ((stateMachine)[0] != 0) && (*machineState != NULL) && ((*machineState)[0] != 0))
            abort();
        return buf;
    }
};
static ZCommand cmd;
#define commandMode cmd

#include "zimpkt_gen.inc"

/*------------------------------------------------------------ for zimreal.py */
extern "C" {

void zp_init(avail_fn a, read_fn r, conn_fn c, drain_fn d)
{
    cb_avail = a;
    cb_read = r;
    cb_conn = c;
    cb_drain = d;
}

/* the bytes the last calls made: n, at most cap (call until 0) */
int zp_take(uint8_t *b, int cap)
{
    int n = (int)out.size() < cap ? (int)out.size() : cap;
    memcpy(b, out.data(), n);
    out.erase(0, n);
    return n;
}

void zp_room(int r) { room0 = r; }

/* ATF<v> (zcommand.ino's case 'f', INCLUDE_CMDRX16); ATZ, AT&F (the reset's) */
void zp_flow(int v)
{
    serial.setXON(true);
    serial.setFlowControlType((FlowControlType)v);
    if (serial.getFlowControlType() == FCT_MANUAL)
        cmd.packetXOn = false;
}
void zp_reset(int fct)
{
    serial.setFlowControlType((FlowControlType)fct);
    serial.setXON(true);
    cmd.packetXOn = false;
    cmd.binType = BTYPE_NORMAL;
}
void zp_psize(int v) { cmd.packetSize = v; }
void zp_bintype(int v) { if (v >= 0 && v < BTYPE_INVALID) cmd.binType = (BinType)v; }

/* readSerialStream's XON and XOFF */
void zp_xon(void)
{
    if (serial.getFlowControlType() == FCT_NORMAL)
        serial.setXON(true);
    else if (serial.getFlowControlType() == FCT_AUTOOFF || serial.getFlowControlType() == FCT_MANUAL) {
        cmd.packetXOn = true;
        if (serial.getFlowControlType() == FCT_MANUAL)
            cmd.sendNextPacket();
    }
}
void zp_xoff(void)
{
    if (serial.getFlowControlType() == FCT_NORMAL)
        serial.setXON(false);
    else if (serial.getFlowControlType() == FCT_AUTOOFF || serial.getFlowControlType() == FCT_MANUAL)
        cmd.packetXOn = false;
}

/* ZCommand::loop's part: 1 if the serial output may go on (isSerialOut) */
int zp_loop(void)
{
    if (serial.isSerialOut()) {
        cmd.sendNextPacket();
        return 1;
    }
    return 0;
}
int zp_serial_out(void) { return serial.isSerialOut(); }

/* a connection made (finishConnectionLink: at the list's end), current */
void zp_add(int id)
{
    WiFiClientNode *n = new WiFiClientNode();
    n->id = id;
    if (conns == null)
        conns = n;
    else {
        WiFiClientNode *l = conns;
        while (l->next != null)
            l = l->next;
        l->next = n;
    }
    cmd.current = n;
}

/* ~WiFiClientNode's unlinking (doHangupCommand's ATH<id>, ATH0) */
void zp_drop(int id)
{
    WiFiClientNode *c = conns;
    while (c != null && c->id != id)
        c = c->next;
    if (c == null)
        return;
    if (conns == c)
        conns = c->next;
    else {
        WiFiClientNode *l = conns;
        while (l != null && l->next != c)
            l = l->next;
        if (l != null)
            l->next = c->next;
    }
    if (cmd.current == c)
        cmd.current = conns;
    if (cmd.nextConn == c)
        cmd.nextConn = conns;
    delete c;
}

/* ATH: every connection; current and nextConn none */
void zp_del_all(void)
{
    while (conns != null)
        zp_drop(conns->id);
    cmd.current = null;
    cmd.nextConn = null;
}

void zp_current(int id)
{
    WiFiClientNode *c = conns;
    while (c != null && c->id != id)
        c = c->next;
    cmd.current = c;
}

/* ATL...: the digits after L (vbuf), its number; the ZResult (ZIGNORE: no answer line) */
int zp_last(const char *digits)
{
    uint8_t vb[32];
    int n = (int)strlen(digits);
    if (n > 30)
        n = 30;
    memcpy(vb, digits, n);
    vb[n] = 0;
    bool isNumber = true;
    for (int i = 0; i < n; ++i)
        if (vb[i] < '0' || vb[i] > '9')
            isNumber = false;
    return (int)cmd.doLastPacket(isNumber ? atoi((char *)vb) : 0, vb, n, isNumber);
}

/* counters: 0 drainForXonXoff, 1 serialOutDeque in packetOut's wait, 2 a null node's isPETSCII */
long zp_count(int k) { return k == 0 ? drains : k == 1 ? deques : nulls; }

}
