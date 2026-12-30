#include "h750_test_hal.h"
#include "uart_cmd.h"
#include "frame_player.h"
#include "firmware_app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); exit(1); } } while (0)
static UART_HandleTypeDef uart;
static uint8_t *receive_byte;
static unsigned starts, stops, faults, count;
static bool stop_pending;
static char response[4096];
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *p, uint8_t *data, uint16_t size)
{ CHECK(p==&uart && size==1); receive_byte=data; p->ErrorCode=0; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *p) { (void)p; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *p, uint8_t *data, uint16_t size, uint32_t timeout)
{ size_t length=strlen(response); (void)p;(void)timeout; CHECK(length+size<sizeof(response)); memcpy(response+length,data,size); response[length+size]='\0'; return HAL_OK; }
uint32_t board_lock(void) { return 0; }
void board_unlock(uint32_t value) { (void)value; }
bool Firmware_Command(const char *text) { (void)text; return false; }
void Firmware_RequestStopISR(void) { ++stops; stop_pending=true; }
void Firmware_RxFaultISR(void) { ++faults; stop_pending=true; }
void FramePlayer_RequestStop(void) { }
void FramePlayer_ResetBuffer(void) { count=0; }
uint32_t FramePlayer_GetLoadedCount(void) { return count; }
PlayerState FramePlayer_GetState(void) { return PLAYER_IDLE; }
uint8_t FramePlayer_Start(void) { if (stop_pending) return 0; ++starts; return 1; }
void FramePlayer_StopImmediate(void) { }
uint8_t FramePlayer_LoadFrameABCD(uint16_t a,uint16_t b,uint16_t c,uint16_t d,uint8_t m)
{ (void)a;(void)b;(void)c;(void)d;(void)m; ++count; return 1; }
static void reset(void)
{
    starts=stops=faults=0; count=1; stop_pending=false; response[0]='\0'; uart.ErrorCode=0;
    UARTCMD_Init(&uart); CHECK(UARTCMD_StartReceiveIT());
}
static void bytes(const unsigned char *text,size_t size)
{ size_t i; for(i=0;i<size;++i) { *receive_byte=text[i]; UARTCMD_RxCpltCallback(&uart); } }
static void inject(const char *text) { bytes((const unsigned char *)text,strlen(text)); }
int main(void)
{
    unsigned i;
    reset(); inject("START\nSTOP\r\n");
    CHECK(stops==1 && response[0]=='\0'); /* No ACK/TX occurs in the receive ISR. */
    UARTCMD_Process(); CHECK(starts==0);
    stop_pending=false; inject("START\n"); UARTCMD_Process(); CHECK(starts==1);
    reset(); inject("STA"); UARTCMD_Process(); inject("RT\nSTOP\n"); UARTCMD_Process(); CHECK(starts==0 && stops==1);
    reset(); inject("STOPX\nXSTOP\n"); UARTCMD_Process(); CHECK(stops==0 && starts==0);
    reset(); bytes((const unsigned char *)"START\0JUNK\n",11); UARTCMD_Process(); CHECK(starts==0);
    CHECK(strstr(response,"ERR:CMD_TOO_LONG")!=NULL);
    reset(); inject("START\n"); uart.ErrorCode=1; UARTCMD_ErrorCallback(&uart); UARTCMD_Process();
    CHECK(faults==1 && starts==0 && strstr(response,"ERR:UART_RX")!=NULL);
    reset(); for(i=0;i<600;++i) inject("X"); inject("START\n"); UARTCMD_Process();
    CHECK(faults>0 && starts==0 && strstr(response,"ERR:RX_OVERFLOW")!=NULL);
    reset(); count=0; inject("DATA,1,2,3,4,255\n"); UARTCMD_Process(); CHECK(count==1 && response[0]=='\0');
    inject("LOAD_DONE\n"); UARTCMD_Process(); CHECK(strstr(response,"ACK:LOAD_DONE,1")!=NULL);
    response[0]='\0'; inject("DATA,65536,2,3,4,255\n"); UARTCMD_Process(); CHECK(count==1 && strstr(response,"ERR:DATA_RANGE")!=NULL);
    response[0]='\0'; inject("DATA,1,2,3,4,255oops\n"); UARTCMD_Process(); CHECK(count==1 && strstr(response,"ERR:BAD_DATA")!=NULL);
    puts("PASS: queued/partial START cancelled by STOP, RX errors/overflow, NUL rejection, original DATA/count protocol");
    return 0;
}
