#include <cmath>
#include "RTE_Components.h"
#include CMSIS_device_header
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_log.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"

extern const unsigned char g_model[];
void uart_init();

namespace {
constexpr int kArenaSize = 3000;
alignas(16) uint8_t tensor_arena[kArenaSize];
}

// Results for the debugger (Watch / Memory view). Index i matches x = i * 2*pi/20.
constexpr int kNumPoints = 21;
volatile float g_x[kNumPoints];        // input
volatile float g_y_model[kNumPoints];  // model output
volatile float g_y_true[kNumPoints];   // sinf(x)
volatile uint32_t g_done;              // incremented after each full pass (0..20 filled)

static void delay() { for (volatile uint32_t i = 0; i < 2000000; ++i) {} }

// User LED0 = PC18, active low
static void led_init()   { PORT_REGS->GROUP[2].PORT_DIRSET = PORT_PC18; PORT_REGS->GROUP[2].PORT_OUTSET = PORT_PC18; }
static void led_toggle() { PORT_REGS->GROUP[2].PORT_OUTTGL = PORT_PC18; }
static void blink(int n) { for (int i = 0; i < n * 2; ++i) { led_toggle(); delay(); } }

int main() {
  led_init();
  blink(3);                 // 3 blinks: firmware is running
  uart_init();
  MicroPrintf("TFLM hello_world on SAME54 started");

  const tflite::Model* model = tflite::GetModel(g_model);
  tflite::MicroMutableOpResolver<1> resolver;
  resolver.AddFullyConnected();
  tflite::MicroInterpreter interp(model, resolver, tensor_arena, kArenaSize);
  if (interp.AllocateTensors() != kTfLiteOk) {
    MicroPrintf("AllocateTensors failed");
    for (;;) { led_toggle(); for (volatile uint32_t i = 0; i < 300000; ++i) {} }  // fast blink = error
  }
  MicroPrintf("Arena used: %d bytes", (int)interp.arena_used_bytes());
  blink(2);                 // 2 blinks: model loaded, tensors allocated

  for (;;) {
    for (int i = 0; i <= 20; ++i) {
      float x = i * (2.0f * 3.14159265f / 20.0f);
      interp.input(0)->data.f[0] = x;
      if (interp.Invoke() != kTfLiteOk) { MicroPrintf("Invoke failed"); continue; }
      float y = interp.output(0)->data.f[0];
      g_x[i] = x; g_y_model[i] = y; g_y_true[i] = sinf(x);
      // print as milli-units (avoids relying on float printf)
      MicroPrintf("x=%d y=%d sin=%d (x1000)", (int)(x * 1000), (int)(y * 1000),
                  (int)(sinf(x) * 1000));
      led_toggle();         // heartbeat: toggles once per inference
      delay();
    }
    ++g_done;   // set a breakpoint here, then read g_x / g_y_model / g_y_true
  }
}
