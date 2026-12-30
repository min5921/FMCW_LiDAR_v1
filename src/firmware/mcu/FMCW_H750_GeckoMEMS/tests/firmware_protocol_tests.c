#include "firmware_app.h"
#include "board_h750.h"
#include "board_profile.h"
#include "frame_player.h"
#include "uart_cmd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)
static char output[8192];
static uint32_t now_us, loaded, fast_stops;
static PlayerState player;
static const char *playback_error;
static bool speed, supply, motor_on, mems_on, reference;
static void append(const char *text) { CHECK(strlen(output)+strlen(text)<sizeof(output)); strcat(output,text); }
void UARTCMD_SendString(const char *text) { append(text); }
void UARTCMD_SendAck(const char *text) { append(text); append("\r\n"); }
void UARTCMD_SendAckCount(const char *prefix, uint32_t count)
{ char text[100]; (void)snprintf(text,sizeof(text),"%s,%lu\r\n",prefix,(unsigned long)count); append(text); }
PlayerState FramePlayer_GetState(void) { return player; }
uint32_t FramePlayer_GetLoadedCount(void) { return loaded; }
const char *FramePlayer_TakeError(void) { const char *e=playback_error; playback_error=NULL; return e; }
void FramePlayer_RequestStop(void) { }
void FramePlayer_StopImmediate(void) { player=loaded ? PLAYER_READY : PLAYER_IDLE; mems_on=false; }
uint32_t board_lock(void) { return 0; }
void board_unlock(uint32_t value) { (void)value; }
uint32_t board_now_us(void) { return now_us; }
bool board_at_speed(void) { return speed; }
void board_watchdog_refresh(void) { }
bool board_reference_only(bool enable) { reference=enable; return true; }
void board_fast_stop_isr(bool gecko) { (void)gecko; ++fast_stops; motor_on=false; reference=false; }
bool board_init(scan_controller_t *scan) { (void)scan; return true; }
static bool motor(void *context, bool on) { (void)context; motor_on=on; return true; }
static void enable(void *context, bool on) { (void)context; mems_on=on; }
static bool write_y(void *context, uint16_t row, bool flyback)
{ (void)context; (void)row; return !flyback || board_profile_apply_pending(); }
static bool pulse(void *context, uint32_t delay, uint32_t width, bool emit)
{ (void)context; (void)delay; (void)width; (void)emit; return true; }
static void cancel(void *context) { (void)context; }
static void power(void *context, bool on) { (void)context; supply=on; }
static void sos(void *context, bool on) { (void)context; (void)on; }
static bool bias(void *context) { (void)context; return true; }
static bool move(void *context, uint16_t step, uint16_t steps, bool to_start)
{ (void)context; (void)step; (void)steps; (void)to_start; return true; }
static bool init(void *context) { (void)context; return true; }
scan_port_t board_scan_port(void)
{
    scan_port_t port={NULL,motor,enable,write_y,pulse,cancel,power,sos,bias,move,init};
    return port;
}

static void reset(void)
{
    memset(output,0,sizeof(output));
    now_us=loaded=fast_stops=0;
    player=PLAYER_IDLE;
    playback_error=NULL;
    speed=supply=motor_on=mems_on=reference=false;
    CHECK(Firmware_Init());
}
static void command(const char *text, const char *reply)
{
    output[0]='\0';
    CHECK(Firmware_Command(text));
    CHECK(strstr(output,reply)!=NULL);
}
static void tick(uint32_t duration)
{
    uint32_t elapsed;
    scan_controller_t *scan=Firmware_Controller();
    for (elapsed=0;elapsed<duration;elapsed+=1000U) {
        now_us+=1000U;
        Firmware_ServiceRequests();
        if (Firmware_GeckoActive()) {
            scan_poll(scan,now_us,speed);
            scan_on_mems_tick(scan,now_us);
        }
        Firmware_Poll();
    }
}
static void test_legacy_routing_and_mode_guards(void)
{
    reset();
    CHECK(!Firmware_GeckoActive());
    CHECK(!Firmware_Command("DATA,1,2,3,4,255"));
    CHECK(!Firmware_Command("CLR"));
    CHECK(!Firmware_Command("START"));
    command("MEMS_START","ERR:MODE_SELECT_GECKO");
    player=PLAYER_PLAYING;
    command("MODE GECKO","ERR:BAD_STATE");
    CHECK(fast_stops==0U);
    player=PLAYER_IDLE;
    command("MODE GECKO","ACK:MODE GECKO");
    CHECK(Firmware_GeckoActive() && fast_stops==1U);
    command("MODE GECKO","ACK:MODE GECKO");
    CHECK(fast_stops==1U); /* Idempotent selection cannot interrupt an owner. */
    command("DATA,1,2,3,4,255","ERR:MODE_SELECT_WAVEFORM");
    command("CLR","ERR:MODE_SELECT_WAVEFORM");
    CHECK(!Firmware_Command("LOAD_DONE"));
    command("REF_ON","ACK:REF_ON");
    CHECK(reference);
    command("MODE WAVEFORM","ACK:MODE WAVEFORM");
    CHECK(!reference && !Firmware_GeckoActive() && fast_stops==2U);
    loaded=73; player=PLAYER_PLAYING;
    output[0]='\0';
    CHECK(Firmware_Command("STOP"));
    CHECK(output[0]=='\0' && Firmware_StopPending());
    CHECK(Firmware_Command("START"));
    CHECK(strstr(output,"ERR:BAD_STATE")!=NULL);
    Firmware_Poll();
    CHECK(strstr(output,"ACK:STOP,73")!=NULL);
    CHECK(loaded==73 && player==PLAYER_READY);
    output[0]='\0';
    playback_error="ERR:PLAYBACK_OVERRUN\r\n";
    Firmware_Poll();
    CHECK(strstr(output,"ERR:PLAYBACK_OVERRUN")!=NULL);
    output[0]='\0';
    Firmware_Poll();
    CHECK(output[0]=='\0');
}
static void test_gecko_features_and_shutdown_ack(void)
{
    reset();
    command("MODE GECKO","ACK:MODE GECKO");
    command("DELAY 100","REQUESTED_US=100");
    command("DELAY +10","REQUESTED_US=110");
    command("DELAY -1","REQUESTED_US=109");
    command("DELAY 0","ERR:BAD_CONFIG");
    command("YAMP 0.250","REQUESTED_PM=250 APPLIED_PM=250");
    command("YAMP 1.001","ERR:BAD_CONFIG");
    command("MEMS_START","ACK:MEMS_START");
    tick(250000U);
    CHECK(Firmware_Controller()->state==SCAN_RUNNING);
    CHECK(Firmware_Controller()->mems_only && mems_on && !motor_on && !supply);
    command("MODE WAVEFORM","ERR:BAD_STATE");
    command("YAMP 0.750","REQUESTED_PM=750 APPLIED_PM=250");
    command("STATUS","MODE=MEMS_ONLY");
    CHECK(strstr(output,"Y_AMP_PM=250 REQUESTED_Y_AMP_PM=750")!=NULL);
    output[0]='\0';
    CHECK(Firmware_Command("STOP"));
    Firmware_Poll();
    CHECK(strstr(output,"ACK:STOP")==NULL);
    CHECK(Firmware_Controller()->state==SCAN_STOPPING);
    tick(225000U);
    CHECK(Firmware_Controller()->state==SCAN_IDLE && !mems_on);
    CHECK(strstr(output,"ACK:STOP,0")!=NULL);
    CHECK(board_profile_amplitude()==750U);
    command("START","ACK:START");
    CHECK(supply && !motor_on);
    tick(500000U);
    CHECK(motor_on);
    Firmware_RequestStopISR();
    CHECK(!motor_on);
    tick(350000U);
    CHECK(!supply && !mems_on && Firmware_Controller()->state==SCAN_IDLE);
}
static void test_uart_fault_parks_and_requires_clear(void)
{
    reset();
    command("MODE GECKO","ACK:MODE GECKO");
    command("MEMS_START","ACK:MEMS_START");
    tick(250000U);
    Firmware_RxFaultISR();
    tick(225000U);
    CHECK(Firmware_Controller()->state==SCAN_FAULT);
    CHECK(Firmware_Controller()->error==SCAN_UART_RX);
    CHECK(!supply && !mems_on && !motor_on);
    command("START","ERR:BAD_STATE");
    command("MODE WAVEFORM","ERR:BAD_STATE");
    command("MODE GECKO","ACK:MODE GECKO");
    command("CLEAR","ACK:CLEAR");
    command("MODE WAVEFORM","ACK:MODE WAVEFORM");
}
int main(void)
{
    test_legacy_routing_and_mode_guards();
    test_gecko_features_and_shutdown_ack();
    test_uart_fault_parks_and_requires_clear();
    puts("PASS: H750 legacy coexistence, mode guards, MEMS/Gecko, delayed STOP ACK, YAMP/DELAY, UART fault");
    return 0;
}
