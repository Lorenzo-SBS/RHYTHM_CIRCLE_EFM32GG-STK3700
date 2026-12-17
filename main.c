/** ***************************************************************************
 * @file    main.c
 * @brief   Trabalho Sistemas Embarcados 2 - Máquina de ritmos
 * @author  Lorenzo Schimith Bergher Surlo
 * @authors HANS JORG ANDREAS SCHNEEBELI - CAMILO ARTURO RODRIGUEZ DIAZ
******************************************************************************/

#include <stdint.h>
#include <stdio.h>

#include "em_device.h"
#include "led.h"
#include "lcd.h"
#include "touch.h"
#include "clock_efm32gg2.h"
#include "uart3.h"
#include "audio.h"

#define SYSTICKDIVIDER 1000
#define TOUCH_PERIOD 10
#define DELAYVAL 5

//Máscara para os botôes, siginifica que todos bits estão nulos, exceto o bit 9 e 10, que são os botões PB9 e PB10
#define BTN1 (1u<<9)    /* PB9  */
#define BTN2 (1u<<10)   /* PB10 */

/* LEDs da placa: PE2 = LED0, PE3 = LED1, mesma ideia aplicada dos botões, geral para os periféricos */
#define RLED_A    (1u<<2)
#define RLED_B    (1u<<3)
#define RLED_ALL  (RLED_A|RLED_B)
#define RLED_SEC  RLED_A            /* LED que pisca sozinho (batida secundaria) */

// Velocidade 
#define SPEED_LEVELS  7             /* niveis 0..6 */
#define STEP_SLOW    1000           /* ms por passo no nivel 0 */
#define STEP_FAST     200           /* ms por passo no nivel 6 */
#define SLIDER_INVERT   1           /* troque para 1 se o sentido ficar invertido */

static volatile uint32_t ticks = 0;

//olha o tempo que o sistema está rodando, a cada 1ms, incrementa o ticks
//de 10 ms em 10ms chama a função Touch_PeriodicProcess() para ler o slider
// quase como um debounce para manter leitura estável
void SysTick_Handler(void) {
static int touchcounter = 0;

    ticks++;

    if( touchcounter != 0 ) {
        touchcounter--;
    } else {
        touchcounter = TOUCH_PERIOD;
        Touch_PeriodicProcess();
    }
}

void Delay(uint32_t v) {
uint32_t lim = ticks+v;
    while ( ticks < lim ) {}
}

/* ---------- Botoes ---------- */
static void Buttons_Init(void) {
    //Clock Management Unit, aqui habilita o clock, e depois clock para os periféricos e para o grupo onde estão os botões, que é o GPIO
    //Valores prefixados da aqruitetura do microcontrolador no cabeçalho, não é necessário alterar
    CMU->HFPERCLKDIV |= CMU_HFPERCLKDIV_HFPERCLKEN;
    CMU->HFPERCLKEN0 |= CMU_HFPERCLKEN0_GPIO;

    /* PB9 e PB10: entrada com pull-up (modo 0x2) */
    GPIO->P[1].MODEH = (GPIO->P[1].MODEH & ~((0xFu<<4) | (0xFu<<8)))
                       | (0x2u<<4) | (0x2u<<8);
    GPIO->P[1].DOUTSET = BTN1 | BTN2;
}

// 1 nos bits dos botoes pressionados 
static unsigned Buttons_Read(void) {
    return (~GPIO->P[1].DIN) & (BTN1 | BTN2);
}

/* ---------- Titulo (campo de cima) ---------- */
#define TRACK_N 3
static int track = 0;                    /* 0,1,2 -> RITMO1, RITMO2, RITMO3 */

static void Title(void) {
    char buf[8] = "RITMO 1";             /* 7 caracteres + terminador */
    buf[6] = (char)('1' + track);
    LCD_WriteAlphanumericDisplay(buf);
}

/* ---------- Velocidade ---------- */
static int      speed_level = 3;         /* 0 = mais lento ... 6 = mais rapido */
static uint32_t step_ms     = 300;

// Arcos do LCD: acende (nivel+1) arcos 
static void Speed_Draw(void) {
int i;
    for( i = 0; i < 8; i++ ) {
        LCD_WriteSpecial((LCD_Code_t)(LCD_ARC0 + i), (i <= speed_level) ? 1 : 0);
    }
}

static void Speed_Set(int level) {
    speed_level = level;
    step_ms = STEP_SLOW
              - (uint32_t)level * (STEP_SLOW - STEP_FAST) / (SPEED_LEVELS - 1);
    Speed_Draw();
    printf("VELOCIDADE nivel %d (%u ms/passo)\n", level, (unsigned)step_ms);
}

// Le o slider. So muda a velocidade enquanto ha um dedo nele. 
static void Slider_Poll(void) {
static int last = -1;                    /* nivel da leitura anterior */
static int stable = 0;                   /* leituras iguais seguidas */
unsigned v = Touch_Read();
unsigned all = (1u << TOUCH_N) - 1;
int i, cnt = 0, sum = 0, level;

    if( v == 0 || (v & all) == all ) {   /* sem toque (ou leitura invalida) */
        last = -1;
        stable = 0;
        return;                          /* mantem a velocidade atual */
    }

    for( i = 0; i < TOUCH_N; i++ ) {
        if( v & (1u << i) ) {
            cnt++;
            sum += i;
        }
    }

    level = (sum * 2) / cnt;             /* media das posicoes: 0..6 */
#if SLIDER_INVERT
    level = (SPEED_LEVELS - 1) - level;
#endif

    if( level == last ) {
        if( stable < 3 ) stable++;
    } else {
        last = level;
        stable = 1;
    }

    if( stable == 2 && level != speed_level ) {
        Speed_Set(level);
    }
}

/* ---------- Ritmos (LEDs + sons) ---------- */
typedef struct {
    //Criei uma estrutura de dados que armazena o nome e o padrão de cada ritmo.
    const char *name;
    const char *pattern;    /* '2' = principal, '1' = secundaria, '.' = pausa */
} Rhythm_t;

static const Rhythm_t rhythms[TRACK_N] = {
    { "Tresillo",  "2..1..1."          },   /*  8 passos */
    { "Son",       "2..1..1...1.1..."  },   /* 16 passos */
    { "Fume-fume", "2.1.1..1.1.."      },   /* 12 passos */
};

static int      playing  = 0;
static int      step     = 0;
static int      pulse_on = 0;
static uint32_t next_step = 0;
static uint32_t pulse_end = 0;

// Acende so os LEDs da mascara; os outros apagam, só o básico 
static void Leds_Show(unsigned mask) {
    GPIO->P[4].DOUTCLR = RLED_ALL;
    GPIO->P[4].DOUTSET = mask;
}

static void Rhythm_Start(void) {
    Audio_Stop();
    Leds_Show(0);
    playing   = 1;
    step      = 0;
    pulse_on  = 0;
    next_step = ticks;                   /* primeiro passo ja */
    printf("PLAY %s\n", rhythms[track].name);
}

static void Rhythm_Stop(void) {
    playing  = 0;
    pulse_on = 0;
    Leds_Show(0);
    Audio_Stop();
}

// Chamada a cada volta do laco principal 
static void Rhythm_Update(void) {
uint32_t now = ticks;
uint32_t pulse = step_ms / 2;            /* o LED fica aceso metade do passo */
const char *p;
char c;

    if( !playing ) return;

    /* termina o pulso do LED */
    if( pulse_on && (int32_t)(now - pulse_end) >= 0 ) {
        Leds_Show(0);
        pulse_on = 0;
    }

    /* chegou a hora do proximo passo? */
    if( (int32_t)(now - next_step) >= 0 ) {
        p = rhythms[track].pattern;
        c = p[step];

        if( c == '2' ) {
            Leds_Show(RLED_ALL);         /* batida principal */
            Audio_PlayMain(step_ms);     /* ... com o som principal */
            //Audio_PlaySecondary(step_ms);  // teste com o som secundário
            pulse_on  = 1;
            pulse_end = now + pulse;
        } else if( c == '1' ) {
            Leds_Show(RLED_SEC);         /* batida secundaria */
            Audio_PlaySecondary(step_ms);/* ... com o som secundario */
            pulse_on  = 1;
            pulse_end = now + pulse;
        } else {
            Leds_Show(0);                /* pausa: silencio */
            pulse_on = 0;
        }

        next_step += step_ms;
        step++;
        if( p[step] == '\0' ) step = 0;  /* volta ao inicio do ciclo */
    }
}

/* ---------- Menu (campo de baixo) ---------- */
#define MENU_N 3

typedef struct {
    const char *name;                    /* ate 4 caracteres */
    void (*action)(void);
} MenuItem_t;

static void Action_Play(void) {
    Rhythm_Start();
}

static void Action_Pause(void) {
    Rhythm_Stop();
    printf("PAUSA\n");
}

static void Action_Next(void) {
    track = (track + 1) % TRACK_N;       /* 1 -> 2 -> 3 -> 1 */
    Title();
    printf("RITMO %d\n", track + 1);
    if( playing ) Rhythm_Start();        /* se estava tocando, troca de ritmo na hora */
}

static const MenuItem_t menu[MENU_N] = {
    { "PLAY", Action_Play  },
    { "PAUS", Action_Pause },
    { "NEXT", Action_Next  },
};

static void Menu_Draw(int sel) {
    char buf[8];
    snprintf(buf, sizeof buf, "%-4s", menu[sel].name);
    LCD_WriteNumericDisplay(buf);
}

int main(void) {
int sel = 0;
unsigned prev = 0;
uint32_t next_poll = 0;

    LED_Init(LED1|LED2);
    Leds_Show(0);                        /* comeca com os LEDs apagados */
    // coloca a origem do clock interno no oscilador externo de critstal com 48MHz
    //(void) recusa o retorno da funcao, ja predefinida na bibliotexa do clock
    (void) SystemCoreClockSet(CLOCK_HFXO,1,1);

    printf("\nStarting......\n");

    SysTick_Config(SystemCoreClock/SYSTICKDIVIDER);

    LCD_Init();
    LCD_SetAll();
    Delay(DELAYVAL);
    LCD_ClearAll();
    Delay(DELAYVAL);

    Touch_Init();
    Buttons_Init();
    Audio_Init();                        /* DAC + timer de 8 kHz */

    __enable_irq();

    Title();
    Menu_Draw(sel);
    Speed_Set(speed_level);              /* velocidade inicial + arcos */

    Audio_PlayMain(500);                 /* TESTE ao ligar: toca o som principal por 0,5 s */

    Delay(2300);

    while (1) {
        Rhythm_Update();                 /* mantem o ritmo andando */

        if( (int32_t)(ticks - next_poll) >= 0 ) {
            unsigned now, pressed;

            next_poll = ticks + 20;      /* le botoes e slider a cada 20 ms */

            Slider_Poll();

            //funcoes para trabalhar os botões com o push-pull e comparando estado atual e anterior
            //depois vao chamar a função de ação do menu de acordo com o botão pressionado
            now = Buttons_Read();
            pressed = now & ~prev;       /* transicao solto -> apertado */
            prev = now;

            if( pressed & BTN1 ) {       /* PB9: proxima opcao do menu */
                sel = (sel + 1) % MENU_N;
                Menu_Draw(sel);
            }
            if( pressed & BTN2 ) {       /* PB10: executa a opcao mostrada */
                menu[sel].action();
            }
        }
    }
}