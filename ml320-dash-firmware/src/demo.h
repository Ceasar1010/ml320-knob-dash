#pragma once
// Demo mode: a simulated ML320 CDI drive loop, so the screen, knob and
// touch can be tested on the bench with nothing connected.
// Serial monitor keys: i ignition on/off, o overheat, e add EGR codes,
// s stop and idle (for testing idle-off), g go (resume the drive loop).
void demoBegin();
void demoTask();
void demoKey(char c);
void demoClearCodes();
