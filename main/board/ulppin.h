// Moves a pin of the PS/2 coprocessor program of FabGL (ps2controller.cpp) to another GPIO while it runs. FabGL takes
// the pins only when the program starts, before the card tells which board this is.
#pragma once
#include <stdint.h>

#include "soc/rtc_io_reg.h"

#include "esp32/ulp.h"

struct UlpPin {
  int number;       // RTC GPIO
  uint32_t reg;     // the register of its pad
  uint32_t enable;  // the bit of its input there
};

// Every instruction FabGL writes for a pin (replace_placeholders): 7 forms. Returns how many were changed.
inline int ulpMovePin(volatile uint32_t * program, int words, UlpPin const & from, UlpPin const & to) {
  static constexpr int FORMS = 7;
  struct Form {
    static uint32_t of(UlpPin const & p, int form) {
      uint32_t input = __builtin_ctz(p.enable), in = (uint32_t)(p.number + RTC_GPIO_IN_NEXT_S);
      ulp_insn_t i = {};
      switch (form) {
      case 0:
        i = (ulp_insn_t)I_WR_REG_BIT(RTC_GPIO_ENABLE_W1TS_REG, (uint32_t)p.number + RTC_GPIO_ENABLE_W1TS_S, 1);
        break;
      case 1:
        i = (ulp_insn_t)I_WR_REG_BIT(RTC_GPIO_ENABLE_W1TC_REG, (uint32_t)p.number + RTC_GPIO_ENABLE_W1TC_S, 1);
        break;
      case 2:
      case 3: i = (ulp_insn_t)I_WR_REG_BIT(p.reg, input, (uint32_t)form - 2); break;
      case 4: i = (ulp_insn_t)I_RD_REG(RTC_GPIO_IN_REG, in, in); break;
      default: i = (ulp_insn_t)I_WR_REG_BIT(RTC_GPIO_OUT_REG, in, (uint32_t)form - 5); break;
      }
      return i.instruction;
    }
  };
  int changed = 0;
  for (int form = 0; form < FORMS; ++form) {
    uint32_t was = Form::of(from, form), now = Form::of(to, form);
    for (int n = 0; n < words; ++n)
      if (program[n] == was) {
        program[n] = now;
        ++changed;
      }
  }
  return changed;
}
