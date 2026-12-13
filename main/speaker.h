#pragma once
// One worker owns all PCM writes. Call start after initializing the shared bus.
void speaker_start(void);
void speaker_post(unsigned events);
