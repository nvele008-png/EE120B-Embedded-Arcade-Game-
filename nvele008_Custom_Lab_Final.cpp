/*        Your Name & E-mail: Neha Velempati & nvele008@ucr.edu

*          Discussion Section: 024

 *         Assignment: Custom Lab Final Project

 *         Exercise Description: [optional - include for your own benefit]

 *        

 *         I acknowledge all content contained herein, excluding template or example code, is my own original work.

 *

 *         Demo Link: https://youtu.be/1j5UUkpwrnM (Video Timestamp in Description Section )
 

 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#include "timerISR.h"
#include "spiAVR.h"

#define NUM_TASKS 5
#define MAX_ALIENS 3
#define ALIENS_PER_LEVEL 3
#define LEVEL_CLEAR_TICKS 80

#define BLACK  0x0000
#define RED    0xF800
#define GREEN  0x07E0
#define BLUE   0x001F
#define YELLOW 0xFFE0
#define WHITE  0xFFFF

#define SWRESET 0x01
#define SLPOUT  0x11
#define COLMOD  0x3A
#define DISPON  0x29
#define CASET   0x2A
#define RASET   0x2B
#define RAMWR   0x2C
#define MADCTL  0x36

#define RGB_RED   0x08
#define RGB_GREEN 0x10
#define RGB_BLUE  0x20

#define SHIP_Y 140
#define ALIEN_Y 15

#define HIGH_SCORE_ADDRESS 0

typedef struct _task {
    signed char state;
    unsigned long period;
    unsigned long elapsedTime;
    int (*TickFct)(int);
} task;

const unsigned long INPUT_PERIOD = 25;
const unsigned long GAME_PERIOD = 25;
const unsigned long LCD_PERIOD = 25;
const unsigned long RGB_PERIOD = 25;
const unsigned long SOUND_PERIOD = 25;
const unsigned long GCD_PERIOD = 25;

task tasks[NUM_TASKS];


// Screen Names

enum Screen_Names {
    NoScreen = -1,
    StartScreen,
    GameScreen,
    LevelClearScreen,
    GameOverScreen,
    WinScreen
};

Screen_Names lastScreen = NoScreen;


// Character Names

enum Character_Names {
    LetterA = 'A',
    LetterC = 'C',
    LetterD = 'D',
    LetterE = 'E',
    LetterG = 'G',
    LetterH = 'H',
    LetterI = 'I',
    LetterL = 'L',
    LetterM = 'M',
    LetterN = 'N',
    LetterO = 'O',
    LetterP = 'P',
    LetterR = 'R',
    LetterS = 'S',
    LetterT = 'T',
    LetterU = 'U',
    LetterV = 'V',
    LetterW = 'W',
    LetterX = 'X',
    LetterY = 'Y',

    NumberZero = '0',
    NumberOne = '1',
    NumberTwo = '2',
    NumberThree = '3',
    NumberFour = '4',
    NumberFive = '5',
    NumberSix = '6',
    NumberSeven = '7',
    NumberEight = '8',
    NumberNine = '9'
};


// Game Variables

int shipX = 54;

int alienX[MAX_ALIENS];

int alienDirection = 1;

bool alienActive[MAX_ALIENS];

int playerBulletX = 0;
int playerBulletY = 0;

bool playerBulletActive = false;

int alienBulletX[MAX_ALIENS];
int alienBulletY[MAX_ALIENS];

bool alienBulletActive[MAX_ALIENS];

bool gameActive = false;
bool gameOver = false;
bool gameWon = false;
bool levelClear = false;

unsigned char lives = 3;
unsigned char level = 1;

unsigned int score = 0;
unsigned int highScore = 0;

unsigned char numberOfAliens = 1;
unsigned char aliensDestroyed = 0;
unsigned char aliensSpawned = 0;

unsigned char alienMoveCounter = 0;
unsigned char levelClearCounter = 0;

unsigned int alienShootCounter[MAX_ALIENS];

unsigned char previousSW = 0;
unsigned char previousStart = 0;

int oldShipX = 54;

int oldAlienX[MAX_ALIENS];

int oldPlayerBulletX = 0;
int oldPlayerBulletY = 0;

int oldAlienBulletX[MAX_ALIENS];
int oldAlienBulletY[MAX_ALIENS];

bool oldPlayerBulletActive = false;

bool oldAlienBulletActive[MAX_ALIENS];
bool oldAlienVisible[MAX_ALIENS];

unsigned char endingTicks = 0;

uint16_t shipColor = BLUE;
uint16_t oldShipColor = BLUE;


// Timer

void TimerISR() {
    TimerFlag = 1;
}


// EEPROM

unsigned char EEPROM_Read(unsigned int address) {

    while (EECR & (1 << EEPE));

    EEAR = address;

    EECR |= (1 << EERE);

    return EEDR;
}

void EEPROM_Write(unsigned int address,
                  unsigned char data) {

    if (EEPROM_Read(address) == data) {
        return;
    }

    while (EECR & (1 << EEPE));

    while (SPMCSR & (1 << SELFPRGEN));

    unsigned char oldSREG = SREG;

    cli();

    EEAR = address;
    EEDR = data;

    EECR &= ~((1 << EEPM1) | (1 << EEPM0));

    asm volatile(
        "sbi %0, %1\n\t"
        "sbi %0, %2\n\t"
        :
        : "I" (_SFR_IO_ADDR(EECR)),
          "I" (EEMPE),
          "I" (EEPE)
        : "memory"
    );

    SREG = oldSREG;
}


// ADC

void ADC_init() {

    ADMUX = 0x40;
    ADCSRA = 0x87;
}

uint16_t ADC_read(uint8_t channel) {

    ADMUX = 0x40 | (channel & 0x07);

    ADCSRA |= 0x40;

    while (ADCSRA & 0x40);

    return ADC;
}


// LCD Initialization

void HardwareReset() {

    PORTD &= ~0x40;

    _delay_ms(200);

    PORTD |= 0x40;

    _delay_ms(200);
}

void Send_Command(uint8_t command) {

    PORTD &= ~0x80;

    PORTB &= ~0x04;

    SPI_SEND(command);

    PORTB |= 0x04;
}

void Send_Data(uint8_t data) {

    PORTD |= 0x80;

    PORTB &= ~0x04;

    SPI_SEND(data);

    PORTB |= 0x04;
}

void ST7735_init() {

    SPI_INIT();

    HardwareReset();

    Send_Command(SWRESET);

    _delay_ms(150);

    Send_Command(SLPOUT);

    _delay_ms(200);

    Send_Command(COLMOD);

    Send_Data(0x05);

    _delay_ms(10);

    Send_Command(MADCTL);

    Send_Data(0xC0);

    Send_Command(DISPON);

    _delay_ms(200);
}


// Draw Rectangle

void LCD_FillRect(uint8_t x, uint8_t y,
                  uint8_t w, uint8_t h,
                  uint16_t color) {

    if (x >= 128 || y >= 160 ||
        w == 0 || h == 0) {
        return;
    }

    if (x + w > 128) {
        w = 128 - x;
    }

    if (y + h > 160) {
        h = 160 - y;
    }

    Send_Command(CASET);

    Send_Data(0x00);
    Send_Data(x);
    Send_Data(0x00);
    Send_Data(x + w - 1);

    Send_Command(RASET);

    Send_Data(0x00);
    Send_Data(y);
    Send_Data(0x00);
    Send_Data(y + h - 1);

    Send_Command(RAMWR);

    PORTD |= 0x80;

    PORTB &= ~0x04;

    for (uint16_t i = 0;
         i < (uint16_t)w * h; i++) {

        SPI_SEND(color >> 8);
        SPI_SEND(color & 0xFF);
    }

    PORTB |= 0x04;
}


// LCD Characters

void DrawChar(uint8_t x, uint8_t y,
              char c, uint8_t scale,
              uint16_t color) {

    const uint8_t *rows;

    switch (c) {

        case LetterA: {
            static const uint8_t p[7] =
                {14,17,17,31,17,17,17};
            rows = p;
            break;
        }

        case LetterC: {
            static const uint8_t p[7] =
                {14,17,16,16,16,17,14};
            rows = p;
            break;
        }

        case LetterD: {
            static const uint8_t p[7] =
                {30,17,17,17,17,17,30};
            rows = p;
            break;
        }

        case LetterE: {
            static const uint8_t p[7] =
                {31,16,16,30,16,16,31};
            rows = p;
            break;
        }

        case LetterG: {
            static const uint8_t p[7] =
                {14,17,16,23,17,17,15};
            rows = p;
            break;
        }

        case LetterH: {
            static const uint8_t p[7] =
                {17,17,17,31,17,17,17};
            rows = p;
            break;
        }

        case LetterI: {
            static const uint8_t p[7] =
                {14,4,4,4,4,4,14};
            rows = p;
            break;
        }

        case LetterL: {
            static const uint8_t p[7] =
                {16,16,16,16,16,16,31};
            rows = p;
            break;
        }

        case LetterM: {
            static const uint8_t p[7] =
                {17,27,21,21,17,17,17};
            rows = p;
            break;
        }

        case LetterN: {
            static const uint8_t p[7] =
                {17,25,21,19,17,17,17};
            rows = p;
            break;
        }

        case LetterO: {
            static const uint8_t p[7] =
                {14,17,17,17,17,17,14};
            rows = p;
            break;
        }

        case LetterP: {
            static const uint8_t p[7] =
                {30,17,17,30,16,16,16};
            rows = p;
            break;
        }

        case LetterR: {
            static const uint8_t p[7] =
                {30,17,17,30,20,18,17};
            rows = p;
            break;
        }

        case LetterS: {
            static const uint8_t p[7] =
                {15,16,16,14,1,1,30};
            rows = p;
            break;
        }

        case LetterT: {
            static const uint8_t p[7] =
                {31,4,4,4,4,4,4};
            rows = p;
            break;
        }

        case LetterU: {
            static const uint8_t p[7] =
                {17,17,17,17,17,17,14};
            rows = p;
            break;
        }

        case LetterV: {
            static const uint8_t p[7] =
                {17,17,17,17,17,10,4};
            rows = p;
            break;
        }

        case LetterW: {
            static const uint8_t p[7] =
                {17,17,17,21,21,21,10};
            rows = p;
            break;
        }

        case LetterX: {
            static const uint8_t p[7] =
                {17,17,10,4,10,17,17};
            rows = p;
            break;
        }

        case LetterY: {
            static const uint8_t p[7] =
                {17,17,10,4,4,4,4};
            rows = p;
            break;
        }

        case NumberZero: {
            static const uint8_t p[7] =
                {14,17,19,21,25,17,14};
            rows = p;
            break;
        }

        case NumberOne: {
            static const uint8_t p[7] =
                {4,12,4,4,4,4,14};
            rows = p;
            break;
        }

        case NumberTwo: {
            static const uint8_t p[7] =
                {14,17,1,2,4,8,31};
            rows = p;
            break;
        }

        case NumberThree: {
            static const uint8_t p[7] =
                {30,1,1,14,1,1,30};
            rows = p;
            break;
        }

        case NumberFour: {
            static const uint8_t p[7] =
                {2,6,10,18,31,2,2};
            rows = p;
            break;
        }

        case NumberFive: {
            static const uint8_t p[7] =
                {31,16,16,30,1,1,30};
            rows = p;
            break;
        }

        case NumberSix: {
            static const uint8_t p[7] =
                {14,16,16,30,17,17,14};
            rows = p;
            break;
        }

        case NumberSeven: {
            static const uint8_t p[7] =
                {31,1,2,4,8,8,8};
            rows = p;
            break;
        }

        case NumberEight: {
            static const uint8_t p[7] =
                {14,17,17,14,17,17,14};
            rows = p;
            break;
        }

        case NumberNine: {
            static const uint8_t p[7] =
                {14,17,17,15,1,1,14};
            rows = p;
            break;
        }

        default:
            return;
    }

    for (uint8_t r = 0; r < 7; r++) {

        for (uint8_t col = 0; col < 5; col++) {

            if (rows[r] & (0x10 >> col)) {

                LCD_FillRect(
                    x + col * scale,
                    y + r * scale,
                    scale,
                    scale,
                    color
                );
            }
        }
    }
}


// Draw Text

void DrawText(uint8_t x, uint8_t y,
              const char *text,
              uint8_t scale,
              uint16_t color) {

    while (*text) {

        DrawChar(x, y, *text, scale, color);

        x += 6 * scale;

        text++;
    }
}


// Draw Number

void DrawNumber(uint8_t y,
                unsigned int value,
                uint8_t scale) {

    char number[4];

    uint8_t n = 0;

    if (value >= 100) {

        number[n++] = NumberZero + value / 100;
    }

    if (value >= 10) {

        number[n++] =
            NumberZero + (value / 10) % 10;
    }

    number[n++] = NumberZero + value % 10;

    number[n] = '\0';

    DrawText(
        (128 - (6 * n - 1) * scale) / 2,
        y,
        number,
        scale,
        YELLOW
    );
}


// Start Screen

void DrawStartScreen() {

    DrawText(35, 20, "SPACE", 2, GREEN);

    DrawText(17, 40, "INVADERS", 2, GREEN);

    DrawText(5, 75, "HIGH SCORE", 2, WHITE);

    DrawNumber(95, highScore, 3);

    DrawText(31, 135, "PRESS START", 1, WHITE);
}


// Level Clear Screen

void DrawLevelClear() {

    DrawText(31, 30, "LEVEL CLEAR", 1, GREEN);

    DrawText(35, 60, "SCORE", 2, WHITE);

    DrawNumber(85, score, 3);

    DrawText(28, 130, "NEXT LEVEL", 1, WHITE);

    DrawChar(
        94, 130,
        NumberZero + level + 1,
        1, WHITE
    );
}


// Final Score Screen

void DrawFinalScore() {

    if (gameWon) {

        DrawText(23, 30, "YOU WIN", 2, GREEN);
    }

    else {

        DrawText(11, 30, "GAME OVER", 2, RED);
    }

    DrawText(35, 60, "SCORE", 2, WHITE);

    DrawNumber(80, score, 3);

    DrawText(35, 110, "HIGH SCORE", 1, WHITE);

    DrawNumber(120, highScore, 2);

    DrawText(31, 145, "PRESS RESET", 1, WHITE);
}


// Spaceship

void DrawShip(int x, uint16_t color) {

    LCD_FillRect(
        x + 8, SHIP_Y,
        4, 5, color
    );

    LCD_FillRect(
        x + 4, SHIP_Y + 5,
        12, 5, color
    );

    LCD_FillRect(
        x, SHIP_Y + 10,
        20, 6, color
    );
}


// Alien

void DrawAlien(int x, uint16_t color) {

    LCD_FillRect(
        x, ALIEN_Y,
        20, 9, color
    );

    LCD_FillRect(
        x + 7, ALIEN_Y + 9,
        6, 5, color
    );
}


// Buzzer Sounds

void Buzzer_Shoot() {

    for (uint8_t i = 0; i < 10; i++) {

        PORTD |= 0x08;

        _delay_us(500);

        PORTD &= ~0x08;

        _delay_us(500);
    }
}

void Buzzer_EnemyDestroyed() {

    for (uint8_t i = 0; i < 20; i++) {

        PORTD |= 0x08;

        _delay_us(250);

        PORTD &= ~0x08;

        _delay_us(250);
    }
}

void Buzzer_LifeLost() {

    for (uint8_t i = 0; i < 5; i++) {

        PORTD |= 0x08;

        _delay_us(1000);

        PORTD &= ~0x08;

        _delay_us(1000);
    }
}


// Initialize Aliens

void InitializeAliens() {

    if (level <= 2) {

        numberOfAliens = 1;
    }

    else if (level == 3) {

        numberOfAliens = 2;
    }

    else {

        numberOfAliens = 3;
    }

    aliensDestroyed = 0;

    aliensSpawned = numberOfAliens;

    alienMoveCounter = 0;

    alienDirection = 1;

    for (int i = 0; i < MAX_ALIENS; i++) {

        alienActive[i] = (i < numberOfAliens);

        alienX[i] =
            ((i + 1) * 128) /
            (numberOfAliens + 1) - 10;

        alienBulletX[i] = 0;

        alienBulletY[i] = 0;

        alienBulletActive[i] = false;

        alienShootCounter[i] = i * 10;
    }
}


// Spawn Replacement Alien

void SpawnAlien(int i) {

    if (numberOfAliens == 1) {

        alienX[i] = 54;
    }

    else {

        for (int j = 0; j < MAX_ALIENS; j++) {

            if (alienActive[j] && j != i) {

                if (alienX[j] >= 54) {

                    alienX[i] = alienX[j] - 40;
                }

                else {

                    alienX[i] = alienX[j] + 40;
                }

                break;
            }
        }
    }

    alienActive[i] = true;

    alienBulletActive[i] = false;

    alienShootCounter[i] = 0;

    aliensSpawned++;
}


// Move All Aliens Together

void MoveAliens() {

    alienMoveCounter++;

    if (alienMoveCounter >= 3) {

        alienMoveCounter = 0;

        bool changeDirection = false;

        for (int i = 0; i < MAX_ALIENS; i++) {

            if (alienActive[i]) {

                int nextX =
                    alienX[i] +
                    alienDirection * level;

                if (nextX > 108 || nextX < 0) {

                    changeDirection = true;
                }
            }
        }

        if (changeDirection) {

            alienDirection = -alienDirection;
        }

        for (int i = 0; i < MAX_ALIENS; i++) {

            if (alienActive[i]) {

                alienX[i] +=
                    alienDirection * level;
            }
        }
    }
}


// Finish Game

void FinishGame() {

    gameActive = false;

    playerBulletActive = false;

    for (int i = 0; i < MAX_ALIENS; i++) {

        alienBulletActive[i] = false;
    }

    endingTicks = 12;

    if (score > highScore) {

        highScore = score;

        EEPROM_Write(
            HIGH_SCORE_ADDRESS,
            (unsigned char)highScore
        );
    }
}


// Reset Game

void ResetGame() {

    shipX = 54;

    lives = 3;

    score = 0;

    level = 1;

    levelClearCounter = 0;

    endingTicks = 0;

    playerBulletActive = false;

    gameActive = false;

    gameOver = false;

    gameWon = false;

    levelClear = false;

    shipColor = BLUE;

    InitializeAliens();

    PORTD &= ~0x08;
}


// Collision Detection

bool Collision(int x1, int y1,
               int w1, int h1,
               int x2, int y2,
               int w2, int h2) {

    return (x1 < x2 + w2 &&
            x1 + w1 > x2 &&
            y1 < y2 + h2 &&
            y1 + h1 > y2);
}


// Task 1: Input

enum Input_States {

    InputStart,
    InputRead
};

int TickFct_Input(int state) {

    // Transitions

    switch (state) {

        case InputStart:

            state = InputRead;
            break;

        case InputRead:

            state = InputRead;
            break;

        default:

            state = InputStart;
            break;
    }

    // State Actions

    switch (state) {

        case InputRead: {

            uint16_t x = ADC_read(0);

            unsigned char start =
                (PINB & 0x02) >> 1;

            unsigned char reset =
                (PIND & 0x04) >> 2;

            unsigned char sw =
                !(PINB & 0x01);

            if (reset) {

                ResetGame();
            }

            else if (start && !previousStart &&
                     !gameActive &&
                     !gameOver && !gameWon) {

                gameActive = true;

                shipColor = GREEN;
            }

            if (gameActive && !levelClear) {

                if (x < 400 && shipX > 0) {

                    shipX -= 2;
                }

                else if (x > 600 && shipX < 108) {

                    shipX += 2;
                }

                if (sw && !previousSW &&
                    !playerBulletActive) {

                    playerBulletX = shipX + 9;

                    playerBulletY = SHIP_Y - 6;

                    playerBulletActive = true;

                    Buzzer_Shoot();
                }
            }

            previousSW = sw;

            previousStart = start;

            break;
        }
    }

    return state;
}


// Task 2: Game

enum Game_States {

    GameStart,
    GameWait,
    GamePlay
};

int TickFct_Game(int state) {

    // Transitions

    switch (state) {

        case GameStart:

            state = GameWait;
            break;

        case GameWait:

            if (gameActive) {

                state = GamePlay;
            }

            break;

        case GamePlay:

            if (!gameActive) {

                state = GameWait;
            }

            break;

        default:

            state = GameStart;
            break;
    }

    // State Actions

    switch (state) {

        case GameWait:

            break;

        case GamePlay:

            // Level Clear Message

            if (levelClear) {

                levelClearCounter++;

                if (levelClearCounter >=
                    LEVEL_CLEAR_TICKS) {

                    levelClear = false;

                    levelClearCounter = 0;

                    level++;

                    InitializeAliens();
                }

                break;
            }


            // Move All Aliens Together

            MoveAliens();


            // Player Projectile

            if (playerBulletActive) {

                playerBulletY -= 4;

                if (playerBulletY < 0) {

                    playerBulletActive = false;
                }

                else {

                    for (int i = 0;
                         i < MAX_ALIENS; i++) {

                        if (alienActive[i] &&
                            Collision(
                                playerBulletX,
                                playerBulletY,
                                2, 6,
                                alienX[i],
                                ALIEN_Y,
                                20, 14)) {

                            playerBulletActive = false;

                            alienActive[i] = false;

                            alienBulletActive[i] = false;

                            score += 10;

                            aliensDestroyed++;

                            Buzzer_EnemyDestroyed();


                            // Level Completed

                            if (aliensDestroyed >=
                                ALIENS_PER_LEVEL) {

                                if (level == 5) {

                                    gameWon = true;

                                    FinishGame();
                                }

                                else {

                                    levelClear = true;

                                    levelClearCounter = 0;
                                }
                            }


                            // Spawn Another Alien

                            else if (aliensSpawned <
                                     ALIENS_PER_LEVEL) {

                                SpawnAlien(i);
                            }

                            break;
                        }
                    }
                }
            }


            // Stop Shooting Between Levels

            if (levelClear || !gameActive) {

                for (int i = 0;
                     i < MAX_ALIENS; i++) {

                    alienBulletActive[i] = false;
                }

                break;
            }


            // Alien Shooting

            for (int i = 0;
                 i < MAX_ALIENS; i++) {

                if (alienActive[i] &&
                    !alienBulletActive[i]) {

                    alienShootCounter[i]++;

                    if (alienShootCounter[i] >= 40) {

                        alienBulletX[i] = alienX[i] + 9;

                        alienBulletY[i] = ALIEN_Y + 14;

                        alienBulletActive[i] = true;

                        alienShootCounter[i] = 0;
                    }
                }


                // Move Alien Projectiles

                if (alienBulletActive[i]) {

                    alienBulletY[i] += 2 + level;


                    // Collision With Spaceship

                    if (Collision(
                            alienBulletX[i],
                            alienBulletY[i],
                            2, 6,
                            shipX,
                            SHIP_Y,
                            20, 16)) {

                        alienBulletActive[i] = false;

                        if (lives > 0) {

                            lives--;
                        }

                        Buzzer_LifeLost();


                        // Game Over

                        if (lives == 0) {

                            gameOver = true;

                            shipColor = RED;

                            FinishGame();

                            break;
                        }
                    }

                    else if (alienBulletY[i] > 154) {

                        alienBulletActive[i] = false;
                    }
                }
            }

            break;
    }

    return state;
}


// Task 3: LCD

enum LCD_States {

    LCDStart,
    LCDUpdate
};

int TickFct_LCD(int state) {

    // Transitions

    switch (state) {

        case LCDStart:

            state = LCDUpdate;
            break;

        case LCDUpdate:

            state = LCDUpdate;
            break;

        default:

            state = LCDStart;
            break;
    }

    // State Actions

    switch (state) {

        case LCDUpdate: {

            Screen_Names screen = StartScreen;

            if (gameOver) {

                screen = GameOverScreen;
            }

            else if (gameWon) {

                screen = WinScreen;
            }

            else if (levelClear) {

                screen = LevelClearScreen;
            }

            else if (gameActive) {

                screen = GameScreen;
            }


            // Change LCD Screen

            if (screen != lastScreen) {

                LCD_FillRect(
                    0, 0, 128, 160, BLACK
                );

                lastScreen = screen;

                oldPlayerBulletActive = false;

                for (int i = 0;
                     i < MAX_ALIENS; i++) {

                    oldAlienVisible[i] = false;

                    oldAlienBulletActive[i] = false;
                }


                // Named Screen Cases

                switch (screen) {

                    case StartScreen:

                        DrawStartScreen();
                        break;

                    case GameScreen:

                        break;

                    case LevelClearScreen:

                        DrawLevelClear();
                        break;

                    case GameOverScreen:

                        DrawFinalScore();
                        break;

                    case WinScreen:

                        DrawFinalScore();
                        break;

                    default:

                        break;
                }
            }


            // Only Draw During Gameplay

            if (screen != GameScreen) {

                break;
            }


            // Erase Old Spaceship

            if (shipX != oldShipX ||
                shipColor != oldShipColor) {

                LCD_FillRect(
                    oldShipX,
                    SHIP_Y,
                    20, 16,
                    BLACK
                );
            }


            // Erase Old Player Projectile

            if (oldPlayerBulletActive) {

                LCD_FillRect(
                    oldPlayerBulletX,
                    oldPlayerBulletY,
                    2, 6,
                    BLACK
                );
            }


            // Erase Old Aliens and Projectiles

            for (int i = 0;
                 i < MAX_ALIENS; i++) {

                if (oldAlienVisible[i] &&
                    (!alienActive[i] ||
                     oldAlienX[i] != alienX[i])) {

                    LCD_FillRect(
                        oldAlienX[i],
                        ALIEN_Y,
                        20, 14,
                        BLACK
                    );
                }

                if (oldAlienBulletActive[i]) {

                    LCD_FillRect(
                        oldAlienBulletX[i],
                        oldAlienBulletY[i],
                        2, 6,
                        BLACK
                    );
                }
            }


            // Draw Spaceship

            DrawShip(shipX, shipColor);


            // Draw All Active Aliens

            for (int i = 0;
                 i < MAX_ALIENS; i++) {

                if (alienActive[i]) {

                    DrawAlien(alienX[i], GREEN);
                }
            }


            // Draw Player Projectile

            if (playerBulletActive) {

                LCD_FillRect(
                    playerBulletX,
                    playerBulletY,
                    2, 6,
                    YELLOW
                );
            }


            // Draw All Alien Projectiles

            for (int i = 0;
                 i < MAX_ALIENS; i++) {

                if (alienBulletActive[i]) {

                    LCD_FillRect(
                        alienBulletX[i],
                        alienBulletY[i],
                        2, 6,
                        RED
                    );
                }
            }


            // Save Previous Positions

            oldShipX = shipX;

            oldShipColor = shipColor;

            oldPlayerBulletX = playerBulletX;

            oldPlayerBulletY = playerBulletY;

            oldPlayerBulletActive =
                playerBulletActive;

            for (int i = 0;
                 i < MAX_ALIENS; i++) {

                oldAlienX[i] = alienX[i];

                oldAlienVisible[i] =
                    alienActive[i];

                oldAlienBulletX[i] =
                    alienBulletX[i];

                oldAlienBulletY[i] =
                    alienBulletY[i];

                oldAlienBulletActive[i] =
                    alienBulletActive[i];
            }

            break;
        }
    }

    return state;
}


// Task 4: RGB LED

enum RGB_States {

    RGBStart,
    RGBUpdate
};

int TickFct_RGB(int state) {

    // Transitions

    switch (state) {

        case RGBStart:

            state = RGBUpdate;
            break;

        case RGBUpdate:

            state = RGBUpdate;
            break;

        default:

            state = RGBStart;
            break;
    }

    // State Actions

    switch (state) {

        case RGBUpdate:

            PORTC &= ~0x38;

            if (lives == 3) {

                PORTC |= RGB_GREEN;
            }

            else if (lives == 2) {

                PORTC |= RGB_RED | RGB_GREEN;
            }

            else if (lives == 1) {

                PORTC |= RGB_RED;
            }

            else {

                PORTC &= ~0x38;
            }

            break;
    }

    return state;
}


// Task 5: Ending Sound

enum Sound_States {

    SoundStart,
    SoundUpdate
};

int TickFct_Sound(int state) {

    // Transitions

    switch (state) {

        case SoundStart:

            state = SoundUpdate;
            break;

        case SoundUpdate:

            state = SoundUpdate;
            break;

        default:

            state = SoundStart;
            break;
    }

    // State Actions

    switch (state) {

        case SoundUpdate:

            if (endingTicks > 0) {

                if (endingTicks % 4 == 0) {

                    for (uint8_t i = 0;
                         i < 20; i++) {

                        PORTD |= 0x08;

                        _delay_us(500);

                        PORTD &= ~0x08;

                        _delay_us(500);
                    }
                }

                endingTicks--;
            }

            break;
    }

    return state;
}


// Main

int main(void) {

    DDRB = 0x2C;

    PORTB = 0x05;

    DDRC = 0x38;

    PORTC = 0x00;

    DDRD = 0xC8;

    PORTD = 0x00;

    ADC_init();

    ST7735_init();


    // Read High Score

    highScore = EEPROM_Read(HIGH_SCORE_ADDRESS);

    if (highScore > 150 ||
        highScore % 10 != 0) {

        highScore = 0;
    }


    // Initialize Game

    ResetGame();


    // Task 1: Input

    tasks[0].period = INPUT_PERIOD;

    tasks[0].state = InputStart;

    tasks[0].elapsedTime = INPUT_PERIOD;

    tasks[0].TickFct = &TickFct_Input;


    // Task 2: Game

    tasks[1].period = GAME_PERIOD;

    tasks[1].state = GameStart;

    tasks[1].elapsedTime = GAME_PERIOD;

    tasks[1].TickFct = &TickFct_Game;


    // Task 3: LCD

    tasks[2].period = LCD_PERIOD;

    tasks[2].state = LCDStart;

    tasks[2].elapsedTime = LCD_PERIOD;

    tasks[2].TickFct = &TickFct_LCD;


    // Task 4: RGB

    tasks[3].period = RGB_PERIOD;

    tasks[3].state = RGBStart;

    tasks[3].elapsedTime = RGB_PERIOD;

    tasks[3].TickFct = &TickFct_RGB;


    // Task 5: Sound

    tasks[4].period = SOUND_PERIOD;

    tasks[4].state = SoundStart;

    tasks[4].elapsedTime = SOUND_PERIOD;

    tasks[4].TickFct = &TickFct_Sound;


    TimerSet(GCD_PERIOD);

    TimerOn();

    while (1) {

        for (unsigned int i = 0;
             i < NUM_TASKS; i++) {

            if (tasks[i].elapsedTime >=
                tasks[i].period) {

                tasks[i].state =
                    tasks[i].TickFct(
                        tasks[i].state
                    );

                tasks[i].elapsedTime = 0;
            }

            tasks[i].elapsedTime += GCD_PERIOD;
        }

        while (!TimerFlag);

        TimerFlag = 0;
    }

    return 0;
}
