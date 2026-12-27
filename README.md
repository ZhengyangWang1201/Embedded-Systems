# Embedded systems

Two STM32F429ZI projects with C firmware, Makefiles and tests that execute the compiled ARM binaries in Unicorn.

| Project | Implementation | Verification |
| --- | --- | --- |
| [PWM brightness controller](STM32-PWM) | 12-bit ADC, 1 kHz carrier and four-second ramp | [ADC and interrupt tests](STM32-PWM/tests/irq.py) |
| [LED sequencer](interrupt-sequencer) | Six channels, shared interrupt line and debounced inputs | [Timing and button tests](interrupt-sequencer/verify.py) |

### PWM controller · Duty cycle over a four-second ramp

[![Calculated PWM response](STM32-PWM/result.png)](STM32-PWM)
