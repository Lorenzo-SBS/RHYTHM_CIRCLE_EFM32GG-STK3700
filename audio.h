#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

void Audio_Init(void);
void Audio_PlayMain(uint32_t max_ms);       /* toca o som da batida principal  */
void Audio_PlaySecondary(uint32_t max_ms);  /* toca o som da batida secundaria */
void Audio_Stop(void);                      /* para os dois, com fade-out      */

#endif