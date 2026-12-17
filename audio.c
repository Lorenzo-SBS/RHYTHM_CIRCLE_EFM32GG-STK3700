
#include <stdint.h>
#include "em_device.h"
#include "audio.h"

// Vetores de audio 
extern const int16_t SAIDA[];
extern const uint32_t SAIDA_COUNT;

extern const int16_t SAIDA2[];
extern const uint32_t SAIDA2_COUNT;

// Configuracoes de audio 
#define AUDIO_RATE        8000u
#define DAC_MID           2048
#define FADE_IN_SAMPLES   16
#define FADE_OUT_SAMPLES  48

//Configuracoes do timer para gerar interrupcoes a cada 1/8000 segundos
#define AUDIO_TIMER          TIMER3
#define AUDIO_TIMER_CLKEN    CMU_HFPERCLKEN0_TIMER3
#define AUDIO_TIMER_IRQn     TIMER3_IRQn
#define AUDIO_TIMER_HANDLER  TIMER3_IRQHandler

// Estrutura de controle de cada audio
typedef struct {
    const int16_t *data;
    uint32_t total;
    int32_t gain;

    volatile uint32_t limit;
    volatile uint32_t pos;
    volatile uint32_t active;

} Voice_t;

// Voz principal e secundaria 
static Voice_t vmain = {0, 0, 256, 0, 0, 0};
static Voice_t vsec  = {0, 0, 192, 0, 0, 0};


// Obtem a proxima amostra do audio 
static int32_t Voice_Next(Voice_t *v) {

    uint32_t pos, left;
    int32_t s, g;

    if (!v->active)
        return 0;

    pos = v->pos;

    if (pos >= v->limit) {
        v->active = 0;
        return 0;
    }

    left = v->limit - pos;

    s = v->data[pos];
    g = v->gain;

    // Fade-in
    if (pos < FADE_IN_SAMPLES)
        g = g * (int32_t)pos / FADE_IN_SAMPLES;

    // Fade-out 
    if (left < FADE_OUT_SAMPLES)
        g = g * (int32_t)left / FADE_OUT_SAMPLES;

    v->pos = pos + 1;

    return (s * g) >> 8;
}


// Inicia a reproducao de uma voz 
static void Voice_Start(Voice_t *v, uint32_t max_ms) {

    uint32_t lim = AUDIO_RATE * max_ms / 1000u;
    uint32_t primask;

    if (lim > v->total)
        lim = v->total;

    primask = __get_PRIMASK();

    __disable_irq();

    v->pos = 0;
    v->limit = lim;
    v->active = 1;

    __set_PRIMASK(primask);
}


// Encerra a reproducao com fade-out
static void Voice_Stop(Voice_t *v) {

    uint32_t lim;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    if (v->active) {

        lim = v->pos + FADE_OUT_SAMPLES;

        if (lim < v->limit)
            v->limit = lim;
    }

    __set_PRIMASK(primask);
}


// Interrupcao do TIMER3: 8000 vezes por segundo
void AUDIO_TIMER_HANDLER(void) {

    int32_t mix;

    // Limpa a flag de overflow
    AUDIO_TIMER->IFC = TIMER_IFC_OF;

    // Soma as duas vozes para produzir a amostra final
    mix = Voice_Next(&vmain) + Voice_Next(&vsec);

    // Limitacao da amplitude 2^15-1 e -2^15
    if (mix > 32767)
        mix = 32767;

    if (mix < -32768)
        mix = -32768;

    // Envia diretamente a amostra ao DAC, aqui o vetor é deslocado em 3 bits para reduzir a amplitude,
    // evitando saturacao do DAC
    DAC0->CH0DATA = (uint32_t)(DAC_MID + (mix >> 3));
}


// Inicializacao do modulo de audio 
void Audio_Init(void) {

    uint32_t presc = 0;

    // Associa os vetores de audio 

    vmain.data = SAIDA;
    vmain.total = SAIDA_COUNT;

    vsec.data = SAIDA2 + 2500;
    vsec.total = SAIDA2_COUNT - 2500;

    // Habilita o clock dos perifericos, já fiz em outro lugar, mas não custa nada repetir aqui

    CMU->HFPERCLKDIV |= CMU_HFPERCLKDIV_HFPERCLKEN;

    CMU->HFPERCLKEN0 |= CMU_HFPERCLKEN0_DAC0
                      | CMU_HFPERCLKEN0_GPIO
                      | AUDIO_TIMER_CLKEN;

    // Desabilita os canais antes da configuracao

    DAC0->CH0CTRL = 0;
    DAC0->CH1CTRL = 0;

    // Calcula o divisor de clock do DAC

    while ((SystemCoreClock >> presc) > 1000000u)
        presc++;

    // Configura o DAC 

    DAC0->CTRL = (presc << _DAC_CTRL_PRESC_SHIFT)
               | DAC_CTRL_CONVMODE_CONTINUOUS
               | DAC_CTRL_OUTMODE_ADC
               | DAC_CTRL_REFSEL_VDD;

    // Desabilita a funcao digital do PC0 

    GPIO->P[2].MODEL &= ~0xFu;

    // Seleciona PC0 como saida analogica alternativa, tava usando outra mas essa porta é a que tinha pino macho e fêmea 

    DAC0->OPA0MUX =
        (DAC0->OPA0MUX & ~((3u << 22) | (31u << 14)))
        | (2u << 22)
        | (1u << 14);

    // Habilita o canal zero do DAC 

    DAC0->CH0CTRL = DAC_CH0CTRL_EN;

    // Valor inicial correspondente ao silencio

    DAC0->CH0DATA = DAC_MID;

    // Configura o TIMER3 para 8 kHz

    AUDIO_TIMER->TOP = SystemCoreClock / AUDIO_RATE - 1;

    AUDIO_TIMER->CNT = 0;

    AUDIO_TIMER->IFC = TIMER_IFC_OF;

    AUDIO_TIMER->IEN = TIMER_IEN_OF;

    NVIC_EnableIRQ(AUDIO_TIMER_IRQn);

    AUDIO_TIMER->CMD = TIMER_CMD_START;
}


// Reproduz a batida principal 
void Audio_PlayMain(uint32_t max_ms) {

    Voice_Start(&vmain, max_ms);
}


// Reproduz a batida secundaria
void Audio_PlaySecondary(uint32_t max_ms) {

    Voice_Start(&vsec, max_ms);
}


// Encerra a reproducao
void Audio_Stop(void) {

    Voice_Stop(&vmain);
    Voice_Stop(&vsec);
}
