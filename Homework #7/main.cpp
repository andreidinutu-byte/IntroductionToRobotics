#include <cmath>
#include <cstdint>
#include <cstdio>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"

// variabile
static const char *TAG = "COCKPIT";
constexpr gpio_num_t LCD_RS = GPIO_NUM_23; // register select, cand e 0 primeste comenzi, cand e 1 primeste caractere de afisat
constexpr gpio_num_t LCD_E = GPIO_NUM_22;    // enable, practic latch de la shift register, cand se face 0 intra toti 4 bitii odata
constexpr gpio_num_t LCD_DATA[4] = {        // fiecare byte e trimis in 2 nibbleuri (4 biti)
    GPIO_NUM_21, GPIO_NUM_19, GPIO_NUM_18, GPIO_NUM_17}; // conteaza ordinea pinilor ca fiecare bit intra in alta ordine, d4,d5,d6,d7
constexpr uint8_t LCD_ROWS = 2;
constexpr uint8_t LCD_COLS = 16; // 2 randuri 16 coloane
enum LcdCustomChar : uint8_t
{ // colectii de caractere
    LCD_CHAR_BAR_1 = 0,
    LCD_CHAR_BAR_2 = 1,
    LCD_CHAR_BAR_3 = 2,
    LCD_CHAR_BAR_4 = 3,
    LCD_CHAR_BAR_5 = 4,   // loading baru exclusiv aici
    LCD_CHAR_ALERT_A = 5, // semnu exclamarii aprins
    LCD_CHAR_ALERT_B = 6, // semnu exclamarii stins
    LCD_CHAR_TARGET = 7}; // asta e targetu (pentru distanta)
constexpr uint8_t CUSTOM_CHARS[8][8] = {
    {0b00000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b00000}, // 8 randuri 5 coloane per casuta, de aia sunt 8*5
    {0b00000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b00000},
    {0b00000, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b00000},
    {0b00000, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b00000},
    {0b00000, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b00000},  // pana aici e doar loading bar
    {0b00100, 0b01110, 0b01110, 0b00100, 0b00100, 0b00000, 0b00100, 0b00000},  // semn exclamarii
    {0b11011, 0b10001, 0b10001, 0b11011, 0b11011, 0b11111, 0b11011, 0b11111},  // semn exclamarii inversat
    {0b00100, 0b01110, 0b11111, 0b11111, 0b11111, 0b01110, 0b00100, 0b00000}}; // target
uint8_t currBuf[LCD_ROWS][LCD_COLS];
uint8_t nextBuf[LCD_ROWS][LCD_COLS]; // sunt initializate cu 0 la pornire

void lcdWriteNibble(uint8_t value)
{
    for (int i = 0; i < 4; ++i)
    { // pentru fiecare din cei 4 pini
        gpio_set_level(LCD_DATA[i], (value >> i) & 1);
    }                         // ia value, bitul de pe pozitia i din value ramane cel mai in dreapta, cu & ia fiecare cifra in parte ca 1 e practic 0b00000001
    esp_rom_delay_us(1);      // data setup time, asteapta sa se stabilizeze tensiunile
    gpio_set_level(LCD_E, 1); // pinu enable ia val 1
    esp_rom_delay_us(2);      // 2 microsecunde ca sa vada
    gpio_set_level(LCD_E, 0); // inapoi la 0
    esp_rom_delay_us(1);
} // inca o stabilizare

void lcdWriteByte(uint8_t value, bool isData)
{
    gpio_set_level(LCD_RS, isData ? 1 : 0); // 1 inseamna ca e caracter de afisat, 0 inseamna ca e comanda
    lcdWriteNibble(value >> 4);             // high nibble first (alea din stanga)
    lcdWriteNibble(value & 0x0F);           // ia din nou value si ii da insert la ce e pe primele 4 poz, low nibble
    esp_rom_delay_us(50);
} // da timp displayului sa afiseze

void lcdCommand(uint8_t cmd)
{                             // daca vrei sa-i dai comanda
    lcdWriteByte(cmd, false); // ii da flag as such
    if (cmd == 0x01 || cmd == 0x02)
    { // daca e comanda de clear/return atunci are nevoie de pauza extra
        esp_rom_delay_us(2000);
    }
}

void lcdData(uint8_t data)
{ // daca vrei sa-i dai de afisat
    lcdWriteByte(data, true);
}

void lcdSetCursor(uint8_t col, uint8_t row)
{
    if (col >= LCD_COLS || row >= LCD_ROWS)
        return; // check sa nu vrea sa desenze inafara limtelor
    lcdCommand((row == 0 ? 0x80 : 0xC0) + col); //asta e comanda set ddram adress
} // randu 0 e la 0x80, randu 1 la 0xc0, coloana o setezi cu adunare

void lcdCreateChar(uint8_t slot, const uint8_t pattern[8])
{
    if (slot >= 8)
        return;
    lcdCommand(0x40 | (slot << 3)); // adresa de start a zonei de caractere custom, si ia al catelea slot e si inmulteste cu cate un octet
    for (int i = 0; i < 8; ++i)
    {
        lcdData(pattern[i] & 0x1F); // masca ca sa fortezi sa ramana doar ultimii 5 biti ca are 5 pixeli casuta
    }
} //cand apelezi asta tb sa muti si cursoru ca sa nu rescrie caracterele custom

// initializare
void configureLcd()
{
    gpio_config_t config = {};
    config.pin_bit_mask = (1ULL << LCD_RS) | (1ULL << LCD_E); // aprinde pinii aia 2 pe pozitia respectiva cu 64 de biti
    for (gpio_num_t pin : LCD_DATA)
    {
        config.pin_bit_mask |= (1ULL << pin); //aici se ocupa sa stearga toate rezidurile
    }
    config.mode = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&config)); // startup initial, asta e safety checku

    gpio_set_level(LCD_RS, 0);
    gpio_set_level(LCD_E, 0);

    vTaskDelay(pdMS_TO_TICKS(50));

    lcdWriteNibble(0x03);
    esp_rom_delay_us(5000);
    lcdWriteNibble(0x03);
    esp_rom_delay_us(5000);
    lcdWriteNibble(0x03);
    esp_rom_delay_us(200); // toate astea il forteaza sa intre pe modul de 8 biti
    lcdWriteNibble(0x02);  // iar aici l-am fortat sa intre pe 4 biti
    esp_rom_delay_us(100); //astea sunt toate din datasheet standard

    lcdCommand(0x28); // function set, ii zici ca el are 2 randuri, el crede ca are doar 1 fara asta
    lcdCommand(0x08); // display off, ca sa nu afiseze ciudat pe restu bootului
    lcdCommand(0x01); // clear display, stergi memoria ca sa se umple cu 32 de casute goale
    lcdCommand(0x06); // entry mode set, ca sa mute cursoru spre dreapta de fiecare data cand scrie o litera
    lcdCommand(0x0C); // display on, aprinzi displayu
    // toate astea afar pe fisa tehnica ca initializare

    for (uint8_t slot = 0; slot < 8; ++slot)
    {
        lcdCreateChar(slot, CUSTOM_CHARS[slot]);
    }                   // copiaza cele 8 caractere custom in memorie
    lcdSetCursor(0, 0); // il face sa se uite inapoi la prima casuta

    for (uint8_t r = 0; r < LCD_ROWS; ++r)
    {
        for (uint8_t c = 0; c < LCD_COLS; ++c)
        {
            currBuf[r][c] = ' ';
            nextBuf[r][c] = ' ';
        }
    }
} // le face pe toate sa nu afiseze nimic

void lcdRecover()
{
    gpio_set_level(LCD_RS, 0);
    gpio_set_level(LCD_E, 0);

    lcdWriteNibble(0x03);
    esp_rom_delay_us(5000);
    lcdWriteNibble(0x03);
    esp_rom_delay_us(5000);
    lcdWriteNibble(0x03);
    esp_rom_delay_us(200);
    lcdWriteNibble(0x02);
    esp_rom_delay_us(100);

    lcdCommand(0x28);
    lcdCommand(0x06);
    lcdCommand(0x0C);

    for (uint8_t slot = 0; slot < 8; ++slot)
    {
        lcdCreateChar(slot, CUSTOM_CHARS[slot]);
    }
    lcdSetCursor(0, 0); //in cazul in care s-a pierdut vreun contact, functia asta reinitializeaza tot, dar mai rapid
    //findca nu ii zice din nou fiecare pin ce e, ci doar reface ecranu

    for (uint8_t r = 0; r < LCD_ROWS; ++r)
    {
        for (uint8_t c = 0; c < LCD_COLS; ++c)
        {
            currBuf[r][c] = 0xFF;}}} //face ecranu sa creada ca s-au schimbat toate caracterele

void lcdClearBuffer()
{
    for (uint8_t r = 0; r < LCD_ROWS; ++r)
    {
        for (uint8_t c = 0; c < LCD_COLS; ++c)
        {
            nextBuf[r][c] = ' ';}}
} // efectiv face ce spune, sterge bufferu incarcat, dar nu si ala afisat (ala afisat tb sa se regaseasca in currbuff)

void lcdSetLine(uint8_t row, const char *text) //cand primeste un text copiaza tot ce intra pe 16 caractere
{
    if (row >= LCD_ROWS || text == nullptr)
        return; // safety neturi

    uint8_t col = 0;
    while (col < LCD_COLS && text[col] != '\0')
    {
        nextBuf[row][col] = static_cast<uint8_t>(text[col]);
        ++col;
    } // copiaza litera cu litera textul dat
    while (col < LCD_COLS)
    {
        nextBuf[row][col] = ' ';
        ++col;
    }} // daca are mai putin de 16 caractere jocu, completeaza cu spatii

void lcdPutChar(uint8_t col, uint8_t row, uint8_t ch) //functia primeste COLOANA RAND
{
    if (col >= LCD_COLS || row >= LCD_ROWS)
        return;
    nextBuf[row][col] = ch;
} // pune un caracter la o pozitie exacta din nextbuf

void lcdDrawProgressBar(uint8_t row, float ratio) //primeste ratio care e calculat inainte de a fi apelata
{
    if (row >= LCD_ROWS)
        return;

    if (ratio < 0.0f)
        ratio = 0.0f;
    if (ratio > 1.0f)
        ratio = 1.0f;

    int totalPixels = static_cast<int>(ratio * 80.0f + 0.5f); // rotunjire la cel mai apropiat intreg, ai 80 de pixeli wide

    for (uint8_t col = 0; col < LCD_COLS; ++col)
    {
        int cellPixels = totalPixels - (col * 5); // cati pixeli de umplut mai sunt incepand cu casuta asta
        if (cellPixels >= 5)
        { // daca sunt mai multi de 5 umple toata casuta
            nextBuf[row][col] = LCD_CHAR_BAR_5;
        }
        else if (cellPixels > 0)
        { // cat e nevoie din casuta
            nextBuf[row][col] = static_cast<uint8_t>(cellPixels - 1);
        }
        else
        { // lasa casuta goala
            nextBuf[row][col] = ' ';
        }
    }
}

void lcdCommit()
{
    for (uint8_t row = 0; row < LCD_ROWS; ++row)
    {
        int expectedCol = -1;
        for (uint8_t col = 0; col < LCD_COLS; ++col)
        {
            if (nextBuf[row][col] != currBuf[row][col])
            { // daca sunt identice nu mai face schimbarea
                if (col != expectedCol)
                {
                    lcdSetCursor(col, row); 
                }
                lcdData(nextBuf[row][col]); //dupa fiecare dasta cursoru sare la urmatoarea pozitie automat
                currBuf[row][col] = nextBuf[row][col];
                expectedCol = col + 1; //deci aici salvam unde e cursoru, ca sa nu mai apelam functia setcursor degeaba
}}}}

// aici incep codu pt buzzer

constexpr gpio_num_t BUZZER_PIN = GPIO_NUM_16;
constexpr ledc_mode_t BUZZER_MODE = LEDC_LOW_SPEED_MODE; // faptu ca e pe pwm
constexpr ledc_timer_t BUZZER_TIMER = LEDC_TIMER_0;
constexpr ledc_channel_t BUZZER_CHANNEL = LEDC_CHANNEL_0;
constexpr ledc_timer_bit_t BUZZER_DUTY_RES = LEDC_TIMER_10_BIT;
constexpr uint32_t BUZZER_DUTY_ON = 512; // ceva ceva unda cea mai puternica si mai clara (cu cat o duci mai aproape de continuu (1023) cu atat scade volumu, pana la 0)

struct ToneNote
{
    uint32_t freqHz;
    int64_t durationUs;
};

constexpr int TONE_QUEUE_CAP = 16;

ToneNote toneQueue[TONE_QUEUE_CAP];
int toneHead = 0;
int toneTail = 0;
int toneCount = 0; // cate sunt in coada
bool toneActive = false;
int64_t toneEndUs = 0; // momentu in care se termina nota curenta

void configureBuzzer()
{ // initializarea la buzzer
    ledc_timer_config_t timerCfg = {};
    timerCfg.speed_mode = BUZZER_MODE;
    timerCfg.duty_resolution = BUZZER_DUTY_RES;
    timerCfg.timer_num = BUZZER_TIMER;
    timerCfg.freq_hz = 1000;
    timerCfg.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timerCfg));

    ledc_channel_config_t channelCfg = {};
    channelCfg.gpio_num = BUZZER_PIN;
    channelCfg.speed_mode = BUZZER_MODE;
    channelCfg.channel = BUZZER_CHANNEL;
    channelCfg.timer_sel = BUZZER_TIMER;
    channelCfg.duty = 0; // nu se aude la pornire
    channelCfg.hpoint = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&channelCfg));} //toata chestia asta doar asigneaza hardwareu la buzzer

void buzzerSetTone(uint32_t freqHz)
{
    if (freqHz == 0)
    {
        ESP_ERROR_CHECK(ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, 0));
        ESP_ERROR_CHECK(ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL));
        return;}

    ESP_ERROR_CHECK(ledc_set_freq(BUZZER_MODE, BUZZER_TIMER, freqHz)); // pune la nota ceruta buzzeru
    ESP_ERROR_CHECK(ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, BUZZER_DUTY_ON));
    ESP_ERROR_CHECK(ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL));} //se ocupa sa seteze frecventa aia in registru de staging, apoi apply

void buzzerClearQueue()
{
    toneHead = 0;
    toneTail = 0;
    toneCount = 0;
    toneActive = false;
    buzzerSetTone(0);} // face coada 0 complet

void buzzerEnqueue(uint32_t freqHz, uint32_t durationMs)
{
    if (toneCount >= TONE_QUEUE_CAP)
        return;

    toneQueue[toneTail].freqHz = freqHz;
    toneQueue[toneTail].durationUs = static_cast<int64_t>(durationMs) * 1000;
    toneTail = (toneTail + 1) % TONE_QUEUE_CAP;
    ++toneCount;} // adauga cererea in coada si face parcurgere daia rotativa

void buzzerUpdate(int64_t nowUs)
{
    if (toneActive && nowUs >= toneEndUs)
    {
        toneActive = false; // daca merge si a expirat il opreste
        if (toneCount == 0)
        {
            buzzerSetTone(0);}} // il opreste daca nu mai are nmk in coada

    if (!toneActive && toneCount > 0)
    {
        ToneNote note = toneQueue[toneHead];
        toneHead = (toneHead + 1) % TONE_QUEUE_CAP; // avanseaza circular ca inainte
        --toneCount;                                // daca mai apare una in coada o canta pe aia

        buzzerSetTone(note.freqHz);
        toneEndUs = nowUs + note.durationUs;
        toneActive = true;}} // o canta pana se termina

bool buzzerIsBusy()
{
    return toneActive || (toneCount > 0);} // returneaza daca se aude ceva

void sfxStart()
{
    buzzerClearQueue();
    buzzerEnqueue(523, 80); // C5
    buzzerEnqueue(0, 25);   // pauza scurta
    buzzerEnqueue(659, 80); // E5
    buzzerEnqueue(0, 25);
    buzzerEnqueue(784, 140);} // G5

void sfxSuccess(int score)
{
    buzzerClearQueue();
    if (score < 0)
        score = 0;
    constexpr uint32_t OCT4[12] = {
        262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494};
    int step = score % 12;
    uint32_t lowFreq = OCT4[step];
    uint32_t highFreq = OCT4[step] * 2;
    uint32_t lowMs = 10 + step * 5;
    uint32_t highMs = 65 - step * 5;
    buzzerEnqueue(lowFreq, lowMs);
    buzzerEnqueue(highFreq, highMs);
    buzzerEnqueue(lowFreq, lowMs);
    buzzerEnqueue(highFreq, highMs);} //Sheperds style audio, cicleaza prin frecventa, face treaba cu 12 puncte ca sa se repete

void sfxTick(bool highPitch)
{
    if (buzzerIsBusy())
        return;
    buzzerEnqueue(highPitch ? 1350 : 950, 35);} //sare peste asta daca face alt zgomot

void sfxGameOver()
{
    buzzerClearQueue();
    buzzerEnqueue(880, 140);
    buzzerEnqueue(0, 30);
    buzzerEnqueue(660, 140);
    buzzerEnqueue(0, 30);
    buzzerEnqueue(440, 180);
    buzzerEnqueue(0, 30);
    buzzerEnqueue(260, 320);}


constexpr adc_channel_t LDR_ADC_CH = ADC_CHANNEL_6; //ala de lumina
constexpr adc_channel_t JOY_X_CH = ADC_CHANNEL_7;
constexpr adc_channel_t JOY_Y_CH = ADC_CHANNEL_5; //joysticku
constexpr gpio_num_t JOY_SW_PIN = GPIO_NUM_32; //butonu joystick

constexpr int JOY_DEADZONE = 700;
constexpr int64_t SW_DEBOUNCE_US = 30000;

enum JoyDir : uint8_t
{
    JOY_CENTER = 0, // le numeroteaza automat pe restu
    JOY_LEFT,
    JOY_RIGHT,
    JOY_UP,
    JOY_DOWN
};

struct SensorState
{
    int ldrRaw = 0;         // citire raw
    int ldrBaseline = 2000; // lumina ambientala
    bool isDark = false;    // daca e acoperit sau nu senzoru

    int joyX = 2048; // pozitie curenta pe toate
    int joyY = 2048;
    int joyCenterX = 2048;
    int joyCenterY = 2048;
    JoyDir joyDir = JOY_CENTER;
    bool swPressed = false;  // daca e tinut apasat
    bool swJustDown = false; // apasare scurta

    float distanceCm = 50.0f; // 50cm
    bool distValid = false;

    float accelX = 0.0f;
    float accelY = 0.0f;
    float accelZ = 1.0f;
    float gyroMag = 0.0f;};

SensorState sensors;

adc_oneshot_unit_handle_t adcHandle = nullptr;

bool swLastRaw = false;
bool swStableState = false;
int64_t swLastChangeUs = 0;

void configureAdcAndJoystick()
{
    adc_oneshot_unit_init_cfg_t unitCfg = {};
    unitCfg.unit_id = ADC_UNIT_1;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unitCfg, &adcHandle));

    adc_oneshot_chan_cfg_t chanCfg = {};
    chanCfg.bitwidth = ADC_BITWIDTH_12;
    chanCfg.atten = ADC_ATTEN_DB_12; // atenuare de 12db, asa poate masura pana la 3.3v, fara poate doar 1.1

    ESP_ERROR_CHECK(adc_oneshot_config_channel(adcHandle, LDR_ADC_CH, &chanCfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adcHandle, JOY_X_CH, &chanCfg));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adcHandle, JOY_Y_CH, &chanCfg));

    gpio_config_t swCfg = {};
    swCfg.pin_bit_mask = (1ULL << JOY_SW_PIN);
    swCfg.mode = GPIO_MODE_INPUT; // face gpio32 intrare si ii pune pull up resistance, cand butonu nu e apasat citeste 1
    swCfg.pull_up_en = GPIO_PULLUP_ENABLE; //e active low
    ESP_ERROR_CHECK(gpio_config(&swCfg));}

void updateAdcAndJoystick(int64_t nowUs)
{
    ESP_ERROR_CHECK(adc_oneshot_read(adcHandle, LDR_ADC_CH, &sensors.ldrRaw));
    ESP_ERROR_CHECK(adc_oneshot_read(adcHandle, JOY_X_CH, &sensors.joyX));
    ESP_ERROR_CHECK(adc_oneshot_read(adcHandle, JOY_Y_CH, &sensors.joyY)); // citeste valorile si le pune in campurile lui sensors
    // aici incepe pt ldr ala fotorezistent
    int darkEnter = (sensors.ldrBaseline * 75) / 100;
    int darkExit = (sensors.ldrBaseline * 85) / 100; // are un prag intre cand e dark si cand e light, ca sa nu se schimbe intre ele intermitent
    if (!sensors.isDark && sensors.ldrRaw < darkEnter)
    {
        sensors.isDark = true;}
    else if (sensors.isDark && sensors.ldrRaw > darkExit)
    {
        sensors.isDark = false;}

    int dx = sensors.joyX - sensors.joyCenterX;
    int dy = sensors.joyY - sensors.joyCenterY;
    int absDx = dx < 0 ? -dx : dx;
    int absDy = dy < 0 ? -dy : dy;

    if (absDx < JOY_DEADZONE && absDy < JOY_DEADZONE)
    {
        sensors.joyDir = JOY_CENTER;}
    else if (absDx >= absDy)
    {
        sensors.joyDir = (dx < 0) ? JOY_DOWN : JOY_UP;}
    else
    {
        sensors.joyDir = (dy < 0) ? JOY_LEFT : JOY_RIGHT;} // da assign la starile stickului

    bool rawPressed = (gpio_get_level(JOY_SW_PIN) == 0);
    if (rawPressed != swLastRaw)
    { // 1 inseamna neapasat
        swLastRaw = rawPressed;
        swLastChangeUs = nowUs;}

    sensors.swJustDown = false;
    if ((nowUs - swLastChangeUs) >= SW_DEBOUNCE_US && rawPressed != swStableState)
    { // daca e apasat mai mult de 30ms
        swStableState = rawPressed;
        sensors.swPressed = swStableState;
        if (swStableState)
        {
            sensors.swJustDown = true;}}} // il noteaza ca fiind tinut apasat

// initiere senzor ultrasonic
constexpr gpio_num_t US_TRIG_PIN = GPIO_NUM_14; //prin asta ii cere sa dea update la ce citeste esp senzorului
constexpr gpio_num_t US_ECHO_PIN = GPIO_NUM_27;  //senzorul tine high exact cat timp a durat ca sunetul sa se intoarca
constexpr int64_t US_START_TOUT_US = 2000; //2ms e maxim, daca e mai mult inseamna ca nu e ok circuitul
constexpr int64_t US_ECHO_TOUT_US = 6000; //timp max pt echo
constexpr int64_t US_INTERVAL_US = 50000; //pauza intre 2 pinguri, sa nu prinda primu ping la a doua citire

int64_t lastUsPingUs = 0;
int usValidStreak = 0;

void configureUltrasonic()
{
    gpio_config_t trigCfg = {};
    trigCfg.pin_bit_mask = (1ULL << US_TRIG_PIN);
    trigCfg.mode = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&trigCfg));

    gpio_config_t echoCfg = {};
    echoCfg.pin_bit_mask = (1ULL << US_ECHO_PIN);
    echoCfg.mode = GPIO_MODE_INPUT;
    ESP_ERROR_CHECK(gpio_config(&echoCfg));

    gpio_set_level(US_TRIG_PIN, 0);}

bool measureDistanceCm(float &outCm)
{
    if (gpio_get_level(US_ECHO_PIN) == 1)
    {return false;} //verifica sa fi terminat masuratoarea anterioara

    gpio_set_level(US_TRIG_PIN, 0); //safety check
    esp_rom_delay_us(2);
    gpio_set_level(US_TRIG_PIN, 1);
    esp_rom_delay_us(10);
    gpio_set_level(US_TRIG_PIN, 0);

    int64_t waitStart = esp_timer_get_time();
    while (gpio_get_level(US_ECHO_PIN) == 0)
    {
        if ((esp_timer_get_time()-waitStart)>US_START_TOUT_US)// daca a masurat mai mult de 2ms si nu s-a ridicat echo, inseamna ca nu a masurat bine
        {return false;}}

    int64_t pulseStart = esp_timer_get_time();
    while (gpio_get_level(US_ECHO_PIN) == 1)
    {
        if ((esp_timer_get_time() - pulseStart) > US_ECHO_TOUT_US) //daca au trecut 6ms atunci nu a avut ce sa masoare in fata lui
        {return false;}}

    int64_t durationUs = esp_timer_get_time() - pulseStart;
    outCm = static_cast<float>(durationUs) * 0.0343f / 2.0f; //sub 2cm innebuneste si da valori nebune
    return (outCm >= 2.0f && outCm <= 95.0f);} //peste 95 trece de 6ms, nu-i mai convine

void updateUltrasonic(int64_t nowUs)
{
    if ((nowUs - lastUsPingUs) < US_INTERVAL_US)
        return;
    lastUsPingUs = nowUs; //ca la updateallsensors sa sara senzoru ultrasonic daca n-au trecut 100ms

    float rawCm = 0.0f;
    if (measureDistanceCm(rawCm))
    {
        if (usValidStreak < 2)
        {
            ++usValidStreak;}
        if (usValidStreak == 1)
        {
            sensors.distanceCm = rawCm;} //aici daca a dat doar o data valoarea mai parcurge functia o data ca sa se asigure ca nu e o eroare
        else
        {
            sensors.distanceCm = 0.75f * sensors.distanceCm + 0.25f * rawCm; //ia doar 25% din citirile noi ca sa nu sara ca nebunul acu
            sensors.distValid = true;}}
    else
    {
        usValidStreak = 0;
        sensors.distValid = false;
        sensors.distanceCm = 100.0f;}} //daca iei mana si nu mai citeste

constexpr gpio_num_t MPU_SDA_PIN = GPIO_NUM_25;
constexpr gpio_num_t MPU_SCL_PIN = GPIO_NUM_26;
constexpr uint8_t MPU_ADDR = 0x68;

constexpr uint8_t MPU_REG_WHO_AM_I = 0x75;
constexpr uint8_t MPU_REG_PWR_MGMT_1 = 0x6B;
constexpr uint8_t MPU_REG_ACCEL_CONFIG = 0x1C;
constexpr uint8_t MPU_REG_GYRO_CONFIG = 0x1B;
constexpr uint8_t MPU_REG_ACCEL_XOUT_H = 0x3B;

i2c_master_bus_handle_t i2cBus = nullptr;
i2c_master_dev_handle_t mpuDev = nullptr;

esp_err_t mpuWriteRegister(uint8_t reg, uint8_t value)
{
    uint8_t payload[2] = {reg, value};
    return i2c_master_transmit(mpuDev, payload, sizeof(payload), 20);}

esp_err_t mpuReadRegisters(uint8_t startReg, uint8_t *buffer, size_t len)
{
    return i2c_master_transmit_receive(mpuDev, &startReg, 1, buffer, len, 20);
}

int16_t combineBytes(uint8_t highByte, uint8_t lowByte)
{
    return static_cast<int16_t>((static_cast<uint16_t>(highByte) << 8) | lowByte);
}

void configureMpu6050()
{
    i2c_master_bus_config_t busCfg = {};
    busCfg.i2c_port = I2C_NUM_0;
    busCfg.sda_io_num = MPU_SDA_PIN;
    busCfg.scl_io_num = MPU_SCL_PIN;
    busCfg.clk_source = I2C_CLK_SRC_DEFAULT;
    busCfg.glitch_ignore_cnt = 7;
    busCfg.flags.enable_internal_pullup = true;
    ESP_ERROR_CHECK(i2c_new_master_bus(&busCfg, &i2cBus));

    i2c_device_config_t devCfg = {};
    devCfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    devCfg.device_address = MPU_ADDR;
    devCfg.scl_speed_hz = 100000;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(i2cBus, &devCfg, &mpuDev));

    uint8_t whoAmI = 0;
    ESP_ERROR_CHECK(mpuReadRegisters(MPU_REG_WHO_AM_I, &whoAmI, 1));
    ESP_LOGI(TAG, "MPU6050 WHO_AM_I = 0x%02X", whoAmI);
    if (whoAmI != 0x68)
    {
        ESP_LOGW(TAG, "WHO_AM_I != 0x68 (0x%02X)", whoAmI);
    }

    ESP_ERROR_CHECK(mpuWriteRegister(MPU_REG_PWR_MGMT_1, 0x00));
    vTaskDelay(pdMS_TO_TICKS(50));

    ESP_ERROR_CHECK(mpuWriteRegister(MPU_REG_ACCEL_CONFIG, 0x00));
    ESP_ERROR_CHECK(mpuWriteRegister(MPU_REG_GYRO_CONFIG, 0x00));
}

void updateMpu6050()
{
    uint8_t raw[14];
    if (mpuReadRegisters(MPU_REG_ACCEL_XOUT_H, raw, sizeof(raw)) != ESP_OK)
    {
        return;
    }

    int16_t ax = combineBytes(raw[0], raw[1]);
    int16_t ay = combineBytes(raw[2], raw[3]);
    int16_t az = combineBytes(raw[4], raw[5]);
    int16_t gx = combineBytes(raw[8], raw[9]);
    int16_t gy = combineBytes(raw[10], raw[11]);
    int16_t gz = combineBytes(raw[12], raw[13]);

    sensors.accelX = static_cast<float>(ax) / 16384.0f;
    sensors.accelY = static_cast<float>(ay) / 16384.0f;
    sensors.accelZ = static_cast<float>(az) / 16384.0f;

    float gyroX = static_cast<float>(gx) / 131.0f;
    float gyroY = static_cast<float>(gy) / 131.0f;
    float gyroZ = static_cast<float>(gz) / 131.0f;

    sensors.gyroMag = std::fabs(gyroX) + std::fabs(gyroY) + std::fabs(gyroZ);
}

void calibrateSensors()
{
    constexpr int SAMPLES = 20;
    int sumLdr = 0, sumJx = 0, sumJy = 0;

    for (int i = 0; i < SAMPLES; ++i)
    {
        int l = 0, jx = 0, jy = 0;
        adc_oneshot_read(adcHandle, LDR_ADC_CH, &l);
        adc_oneshot_read(adcHandle, JOY_X_CH, &jx);
        adc_oneshot_read(adcHandle, JOY_Y_CH, &jy);
        sumLdr += l;
        sumJx += jx;
        sumJy += jy;
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    sensors.ldrBaseline = sumLdr / SAMPLES;
    sensors.joyCenterX = sumJx / SAMPLES;
    sensors.joyCenterY = sumJy / SAMPLES;

    ESP_LOGI(TAG, "Calibrat: LDR=%d, Joy=(%d,%d)", sensors.ldrBaseline, sensors.joyCenterX, sensors.joyCenterY);
}

void configureAllSensors()
{
    configureAdcAndJoystick();
    configureUltrasonic();
    configureMpu6050();
    calibrateSensors();
}

void updateAllSensors(int64_t nowUs)
{
    updateAdcAndJoystick(nowUs);
    updateUltrasonic(nowUs);
    updateMpu6050();
}

enum GameState : uint8_t
{
    STATE_START = 0,
    STATE_NEXT_CRISIS,
    STATE_ACTIVE_CRISIS,
    STATE_FEEDBACK,
    STATE_GAME_OVER
};

enum CrisisType : uint8_t
{
    CRISIS_SHIELD = 0,
    CRISIS_ECLIPSE,
    CRISIS_CALIBRATE,
    CRISIS_TILT,
    CRISIS_HOLD_STILL,
    CRISIS_VENT,
    CRISIS_COUNT
};

enum VentTarget : uint8_t
{
    VENT_UP = 0,
    VENT_DOWN,
    VENT_LEFT,
    VENT_RIGHT,
    VENT_PRESS
};

constexpr int64_t FEEDBACK_DURATION_US = 650000;
constexpr int64_t CALIBRATE_HOLD_REQ_US = 1000000;
constexpr int64_t HOLD_STILL_GRACE_US = 450000;
constexpr int64_t CRISIS_ARM_DELAY_US = 250000;
constexpr int64_t GAME_OVER_LOCK_US = 400000;
constexpr int64_t RENDER_INTERVAL_US = 10000;
constexpr int64_t CAL_TONE_INTERVAL_US = 60000;

constexpr float SHIELD_THRESHOLD_CM = 12.0f;
constexpr float TILT_THRESHOLD_G = 0.25f;
constexpr float HOLD_STILL_MAX_GYRO = 45.0f;

GameState gameState = STATE_START;
CrisisType currentCrisis = CRISIS_SHIELD;
CrisisType lastCrisis = CRISIS_COUNT;
VentTarget currentVent = VENT_UP;

int score = 0;
int bestScore = 0;

int64_t stateStartUs = 0;
int64_t crisisLimitUs = 3500000;
int64_t calHoldUs = 0;
int64_t lastTickUs = 0;
int64_t lastRenderUs = 0;
int64_t lastCalToneUs = 0;
int64_t lastUpdateUs = 0;

float calTargetCm = 16.0f;
float calHalfWidthCm = 3.0f;
bool tickHighPitch = false;
bool calInZone = false;

bool tiltTargetRight = false;
float tiltRefG = 0.0f;

constexpr const char *NVS_NAMESPACE = "cockpit";
constexpr const char *NVS_KEY_BEST = "best_score";

void configureStorage()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    nvs_handle_t handle;
    err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err == ESP_OK)
    {
        int32_t stored = 0;
        if (nvs_get_i32(handle, NVS_KEY_BEST, &stored) == ESP_OK && stored >= 0)
        {
            bestScore = static_cast<int>(stored);
        }
        nvs_close(handle);
    }

    ESP_LOGI(TAG, "Best score din NVS: %d", bestScore);
}

void onNewBestScore(int newBest)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "Eroare nvs_open: %s", esp_err_to_name(err));
        return;
    }

    err = nvs_set_i32(handle, NVS_KEY_BEST, static_cast<int32_t>(newBest));
    if (err == ESP_OK)
    {
        err = nvs_commit(handle);
    }

    nvs_close(handle);

    if (err == ESP_OK)
    {
        ESP_LOGI(TAG, "Salvat best=%d", newBest);
    }
    else
    {
        ESP_LOGW(TAG, "Eroare salvare NVS: %s", esp_err_to_name(err));
    }
}

const char *getCrisisLabel()
{
    switch (currentCrisis)
    {
    case CRISIS_SHIELD:
        return "SHIELD!";
    case CRISIS_ECLIPSE:
        return "ECLIPSE!";
    case CRISIS_CALIBRATE:
        return calInZone ? "LOCKING..." : "CALIBRATE!";
    case CRISIS_TILT:
        return tiltTargetRight ? "TILT RIGHT" : "TILT LEFT!";
    case CRISIS_HOLD_STILL:
        return "HOLD STILL";
    case CRISIS_VENT:
        switch (currentVent)
        {
        case VENT_UP:
            return "VENT UP!";
        case VENT_DOWN:
            return "VENT DOWN!";
        case VENT_LEFT:
            return "VENT LEFT!";
        case VENT_RIGHT:
            return "VENT RIGHT";
        case VENT_PRESS:
            return "PRESS SW!";
        }
        break;
    default:
        break;
    }
    return "ALERT!";
}

int64_t computeCrisisDurationUs(CrisisType type, int currentScore)
{
    if (type == CRISIS_CALIBRATE)
    {
        int64_t dur = 5500000 - static_cast<int64_t>(currentScore) * 150000;
        return (dur < 3200000) ? 3200000 : dur;
    }
    if (type == CRISIS_HOLD_STILL)
    {
        int64_t dur = 1800000 - static_cast<int64_t>(currentScore) * 20000;
        return (dur < 1400000) ? 1400000 : dur;
    }
    int64_t dur = 3500000 - static_cast<int64_t>(currentScore) * 150000;
    return (dur < 1200000) ? 1200000 : dur;
}

void startNewGame(int64_t nowUs)
{
    lcdRecover();
    score = 0;
    lastCrisis = CRISIS_COUNT;
    stateStartUs = nowUs;
    gameState = STATE_NEXT_CRISIS;
    sfxStart();
    ESP_LOGI(TAG, "Start joc");
}

void triggerCrisisSuccess(int64_t nowUs)
{
    int64_t reactUs = nowUs - stateStartUs;
    if (currentCrisis == CRISIS_TILT)
    {
        lcdRecover();
    }
    ++score;
    stateStartUs = nowUs;
    lastRenderUs = 0;
    gameState = STATE_FEEDBACK;
    sfxSuccess(score);
    ESP_LOGI(TAG, "[%s] OK (%.2fs), score=%d", getCrisisLabel(), static_cast<float>(reactUs) / 1000000.0f, score);
}

void triggerGameOver(int64_t nowUs, const char *reason)
{
    lcdRecover();
    stateStartUs = nowUs;
    gameState = STATE_GAME_OVER;
    sfxGameOver();

    if (score > bestScore)
    {
        bestScore = score;
        onNewBestScore(bestScore);
    }

    ESP_LOGW(TAG, "GAME OVER (%s) | Scor=%d | Best=%d", reason, score, bestScore);
}

void spawnNextCrisis(int64_t nowUs)
{
    CrisisType chosen = static_cast<CrisisType>(esp_random() % CRISIS_COUNT);
    if (chosen == lastCrisis)
    {
        chosen = static_cast<CrisisType>((chosen + 1) % CRISIS_COUNT);
    }

    currentCrisis = chosen;
    lastCrisis = chosen;
    crisisLimitUs = computeCrisisDurationUs(chosen, score);
    stateStartUs = nowUs;
    lastTickUs = nowUs;
    lastCalToneUs = nowUs;
    calHoldUs = 0;
    calInZone = false;
    tickHighPitch = false;

    if (chosen == CRISIS_CALIBRATE)
    {
        calTargetCm = 10.0f + static_cast<float>(esp_random() % 15);
        calHalfWidthCm = 3.0f - static_cast<float>(score) * 0.12f;
        if (calHalfWidthCm < 1.5f)
            calHalfWidthCm = 1.5f;
        buzzerClearQueue();
    }
    else if (chosen == CRISIS_VENT)
    {
        currentVent = static_cast<VentTarget>(esp_random() % 5);
    }
    else if (chosen == CRISIS_TILT)
    {
        tiltTargetRight = (esp_random() % 2) == 1;
        tiltRefG = sensors.accelY;
    }

    gameState = STATE_ACTIVE_CRISIS;
    lastRenderUs = 0;
    ESP_LOGI(TAG, "Criza noua: %s | Timp=%.2fs", getCrisisLabel(), static_cast<float>(crisisLimitUs) / 1000000.0f);
}

void updateCalibrateAudio(int64_t nowUs)
{
    if ((nowUs - lastCalToneUs) < CAL_TONE_INTERVAL_US)
        return;
    lastCalToneUs = nowUs;

    if (!sensors.distValid)
    {
        buzzerSetTone(0);
        return;
    }

    float err = std::fabs(sensors.distanceCm - calTargetCm);
    if (err <= calHalfWidthCm)
    {
        float holdRatio = static_cast<float>(calHoldUs) / static_cast<float>(CALIBRATE_HOLD_REQ_US);
        if (holdRatio > 1.0f)
            holdRatio = 1.0f;
        uint32_t lockFreq = 1100 + static_cast<uint32_t>(holdRatio * 550.0f);
        buzzerSetTone(lockFreq);
    }
    else
    {
        float norm = err / 20.0f;
        if (norm > 1.0f)
            norm = 1.0f;
        uint32_t proxFreq = static_cast<uint32_t>(900.0f - norm * 600.0f);
        buzzerSetTone(proxFreq);
    }
}

void updateActiveCrisis(int64_t nowUs, int64_t dtUs)
{
    int64_t elapsedUs = nowUs - stateStartUs;
    float remainingRatio = 1.0f - (static_cast<float>(elapsedUs) / static_cast<float>(crisisLimitUs));

    if (elapsedUs >= crisisLimitUs)
    {
        if (currentCrisis == CRISIS_HOLD_STILL)
        {
            triggerCrisisSuccess(nowUs);
        }
        else
        {
            triggerGameOver(nowUs, "TIMEOUT");
        }
        return;
    }

    if (currentCrisis != CRISIS_CALIBRATE && remainingRatio <= 0.30f)
    {
        float urgency = remainingRatio / 0.30f;
        int64_t tickIntervalUs = 90000 + static_cast<int64_t>(urgency * 150000.0f);
        if ((nowUs - lastTickUs) >= tickIntervalUs)
        {
            lastTickUs = nowUs;
            tickHighPitch = !tickHighPitch;
            sfxTick(tickHighPitch);
        }
    }

    if (elapsedUs < CRISIS_ARM_DELAY_US)
        return;

    switch (currentCrisis)
    {
    case CRISIS_SHIELD:
        if (sensors.distValid && sensors.distanceCm < SHIELD_THRESHOLD_CM)
        {
            triggerCrisisSuccess(nowUs);
        }
        break;

    case CRISIS_ECLIPSE:
        if (sensors.isDark)
        {
            triggerCrisisSuccess(nowUs);
        }
        break;

    case CRISIS_CALIBRATE:
    {
        float err = std::fabs(sensors.distanceCm - calTargetCm);
        calInZone = sensors.distValid && (err <= calHalfWidthCm);

        if (calInZone)
        {
            calHoldUs += dtUs;
            if (calHoldUs >= CALIBRATE_HOLD_REQ_US)
            {
                triggerCrisisSuccess(nowUs);
                return;
            }
        }
        else
        {
            calHoldUs = (calHoldUs > dtUs) ? (calHoldUs - dtUs) : 0;
        }
        updateCalibrateAudio(nowUs);
        break;
    }

    case CRISIS_TILT:
    {
        float dTilt = sensors.accelY - tiltRefG;
        if (tiltTargetRight && dTilt > TILT_THRESHOLD_G)
        {
            triggerCrisisSuccess(nowUs);
        }
        else if (!tiltTargetRight && dTilt < -TILT_THRESHOLD_G)
        {
            triggerCrisisSuccess(nowUs);
        }
        break;
    }

    case CRISIS_HOLD_STILL:
        if (elapsedUs > HOLD_STILL_GRACE_US && sensors.gyroMag > HOLD_STILL_MAX_GYRO)
        {
            triggerGameOver(nowUs, "MOVED");
        }
        break;

    case CRISIS_VENT:
        if (currentVent == VENT_PRESS)
        {
            if (sensors.swJustDown)
                triggerCrisisSuccess(nowUs);
        }
        else
        {
            JoyDir expected = JOY_CENTER;
            if (currentVent == VENT_UP)
                expected = JOY_UP;
            if (currentVent == VENT_DOWN)
                expected = JOY_DOWN;
            if (currentVent == VENT_LEFT)
                expected = JOY_LEFT;
            if (currentVent == VENT_RIGHT)
                expected = JOY_RIGHT;
            if (sensors.joyDir == expected)
            {
                triggerCrisisSuccess(nowUs);
            }
        }
        break;

    default:
        break;
    }
}

int mapCmToCol(float cm)
{
    int col = 1 + static_cast<int>((cm - 4.0f) / 2.0f);
    if (col < 1)
        col = 1;
    if (col > 14)
        col = 14;
    return col;
}

void drawCalibrateBar()
{
    lcdPutChar(0, 1, '[');
    for (uint8_t c = 1; c <= 14; ++c)
    {
        lcdPutChar(c, 1, '-');
    }
    lcdPutChar(15, 1, ']');

    int zoneStart = mapCmToCol(calTargetCm - calHalfWidthCm);
    int zoneEnd = mapCmToCol(calTargetCm + calHalfWidthCm);
    uint8_t zoneChar = calInZone ? '#' : '=';
    for (int c = zoneStart; c <= zoneEnd; ++c)
    {
        lcdPutChar(static_cast<uint8_t>(c), 1, zoneChar);
    }

    if (sensors.distValid)
    {
        int handCol = mapCmToCol(sensors.distanceCm);
        lcdPutChar(static_cast<uint8_t>(handCol), 1, LCD_CHAR_TARGET);
    }
}

void renderGame(int64_t nowUs)
{
    char line0[40];
    char line1[40];

    switch (gameState)
    {
    case STATE_START:
    {
        lcdSetLine(0, " COCKPIT CRISIS ");
        bool showBest = (bestScore > 0) && (((nowUs / 2000000) % 2) == 1);
        if (showBest)
        {
            snprintf(line1, sizeof(line1), "   BEST: %02d     ", bestScore);
            lcdSetLine(1, line1);
        }
        else
        {
            bool blinkArrow = ((nowUs / 400000) % 2) == 0;
            lcdSetLine(1, blinkArrow ? " > PRESS START  " : "   PRESS START  ");
        }
        break;
    }

    case STATE_ACTIVE_CRISIS:
    {
        snprintf(line0, sizeof(line0), "  %-10sS:%02d", getCrisisLabel(), score);
        lcdSetLine(0, line0);

        bool blinkFrame = ((nowUs / 400000) % 2) == 0;
        lcdPutChar(0, 0, blinkFrame ? LCD_CHAR_ALERT_A : LCD_CHAR_ALERT_B);

        if (currentCrisis == CRISIS_CALIBRATE)
        {
            drawCalibrateBar();
        }
        else
        {
            int64_t elapsedUs = nowUs - stateStartUs;
            float ratio = 1.0f - (static_cast<float>(elapsedUs) / static_cast<float>(crisisLimitUs));
            lcdDrawProgressBar(1, ratio);
        }
        break;
    }

    case STATE_FEEDBACK:
        lcdSetLine(0, "  SYSTEM OK!    ");
        snprintf(line1, sizeof(line1), "   SCORE: %02d    ", score);
        lcdSetLine(1, line1);
        break;

    case STATE_GAME_OVER:
        lcdSetLine(0, " HULL BREACHED! ");
        snprintf(line1, sizeof(line1), " S:%02d   BEST:%02d ", score, bestScore);
        lcdSetLine(1, line1);
        break;

    default:
        break;
    }

    lcdCommit();
}

void gameUpdate(int64_t nowUs)
{
    int64_t dtUs = (lastUpdateUs == 0) ? 0 : (nowUs - lastUpdateUs);
    lastUpdateUs = nowUs;

    switch (gameState)
    {
    case STATE_START:
        if (sensors.swJustDown)
        {
            startNewGame(nowUs);
        }
        break;

    case STATE_NEXT_CRISIS:
        spawnNextCrisis(nowUs);
        break;

    case STATE_ACTIVE_CRISIS:
        updateActiveCrisis(nowUs, dtUs);
        break;

    case STATE_FEEDBACK:
        if ((nowUs - stateStartUs) >= FEEDBACK_DURATION_US)
        {
            gameState = STATE_NEXT_CRISIS;
        }
        break;

    case STATE_GAME_OVER:
        if ((nowUs - stateStartUs) >= GAME_OVER_LOCK_US && sensors.swJustDown)
        {
            startNewGame(nowUs);
        }
        break;
    }

    if ((nowUs - lastRenderUs) >= RENDER_INTERVAL_US)
    {
        lastRenderUs = nowUs;
        renderGame(nowUs);
    }
}

extern "C" void app_main(void)
{
    configureLcd();
    configureBuzzer();
    configureStorage();

    lcdSetLine(0, " COCKPIT CRISIS ");
    lcdSetLine(1, " CALIBRATING... ");
    lcdCommit();
    vTaskDelay(pdMS_TO_TICKS(600));
    configureAllSensors();
    sfxStart();

    ESP_LOGI(TAG, "Ready");

    while (true)
    {
        int64_t nowUs = esp_timer_get_time();

        buzzerUpdate(nowUs);
        updateAllSensors(nowUs);
        gameUpdate(nowUs);

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}