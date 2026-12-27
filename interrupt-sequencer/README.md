# Six-channel LED sequencer

The STM32F429ZI uses EXTI13 for PC13 and polls PF13 because both pins share the interrupt line. A debounced press advances the enabled count. The seventh press clears all six LEDs. The second button changes frequency or moves selection after a two-second hold.

![Enabled LED count and expected transitions at 1 Hz](result.png)

```mermaid
flowchart LR
  A[PC13 interrupt] --> B[30 ms debounce] --> C[Enable or reset]
  D[PF13 polling] --> E{Hold duration}
  E -->|Under 2 s| F[Change frequency]
  E -->|At least 2 s| G[Select next LED]
  C --> H[GPIO outputs]
  F --> H
```

From an ASCII-only path, run `make -f Makefile`, then `python verify.py` with Arm GNU Toolchain and Python Unicorn installed. The test executed the compiled ARM code and passed interrupt vector, 30 ms debouncing, six-channel wraparound, 1 Hz toggling and single long-hold checks. This is an emulator result.

[C firmware](Core/Src/main.c) · [Emulator test](verify.py) · [Build file](Makefile)
