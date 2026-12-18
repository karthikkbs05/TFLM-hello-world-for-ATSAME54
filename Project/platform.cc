// Platform glue for TFLM on SAME54: UART (SERCOM2, PB25=TX/PB24=RX, 115200) + stubs.
#include <cstdarg>
#include <cstdio>
#include "RTE_Components.h"
#include CMSIS_device_header
#include "tensorflow/lite/micro/debug_log.h"
#include "tensorflow/lite/micro/micro_time.h"
#include "tensorflow/lite/micro/system_setup.h"

void uart_init() {
  MCLK_REGS->MCLK_APBBMASK |= MCLK_APBBMASK_SERCOM2_Msk;
  GCLK_REGS->GCLK_PCHCTRL[SERCOM2_GCLK_ID_CORE] = GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;

  // PB24 (even) and PB25 (odd): peripheral mux D
  PORT_REGS->GROUP[1].PORT_PMUX[12] = PORT_PMUX_PMUXE_D | PORT_PMUX_PMUXO_D;
  PORT_REGS->GROUP[1].PORT_PINCFG[24] = PORT_PINCFG_PMUXEN_Msk;
  PORT_REGS->GROUP[1].PORT_PINCFG[25] = PORT_PINCFG_PMUXEN_Msk;

  auto* u = &SERCOM2_REGS->USART_INT;
  u->SERCOM_CTRLA = SERCOM_USART_INT_CTRLA_SWRST_Msk;
  while (u->SERCOM_SYNCBUSY & SERCOM_USART_INT_SYNCBUSY_SWRST_Msk) {}
  u->SERCOM_CTRLA = SERCOM_USART_INT_CTRLA_MODE_USART_INT_CLK |
                    SERCOM_USART_INT_CTRLA_DORD_Msk |      // LSB first
                    SERCOM_USART_INT_CTRLA_TXPO(0) |       // TX on PAD0 (PB25)
                    SERCOM_USART_INT_CTRLA_RXPO(1);        // RX on PAD1 (PB24)
  u->SERCOM_CTRLB = SERCOM_USART_INT_CTRLB_TXEN_Msk | SERCOM_USART_INT_CTRLB_RXEN_Msk;
  u->SERCOM_BAUD = 63020;  // 65536*(1-16*115200/48e6), GCLK0 = 48 MHz
  u->SERCOM_CTRLA |= SERCOM_USART_INT_CTRLA_ENABLE_Msk;
  while (u->SERCOM_SYNCBUSY & SERCOM_USART_INT_SYNCBUSY_ENABLE_Msk) {}
}

static void uart_putc(char c) {
  auto* u = &SERCOM2_REGS->USART_INT;
  while (!(u->SERCOM_INTFLAG & SERCOM_USART_INT_INTFLAG_DRE_Msk)) {}
  u->SERCOM_DATA = (uint8_t)c;
}

extern "C" void DebugLog(const char* format, va_list args) {
  char buf[128];
  vsnprintf(buf, sizeof(buf), format, args);
  for (const char* p = buf; *p; ++p) {
    if (*p == '\n') uart_putc('\r');
    uart_putc(*p);
  }
}

extern "C" int DebugVsnprintf(char* buffer, size_t buf_size, const char* format,
                              va_list vlist) {
  return vsnprintf(buffer, buf_size, format, vlist);
}

namespace tflite {
namespace micro {
uint32_t ticks_per_second() { return 1000; }
uint32_t GetCurrentTimeTicks() { return 0; }
void InitializeTarget() {}
}  // namespace micro
}  // namespace tflite
