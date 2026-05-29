# Stand de Laborator PID — Arduino Mega 2560

Stand pentru control de poziție motor DC cu encoder, PID, afișaj grafic pe TFT și meniu interactiv pe LCD 20×4 cu joystick.

---

## 1. Structura proiectului

```
stand_laborator/
├── stand_laborator.ino     fisier principal (deschide acesta in IDE)
├── config.h                TOTI pinii si constantele
├── encoder.h / .cpp        citire encoder (cu intrerupere)
├── motor.h / .cpp          driver L298N
├── pid.h / .cpp            algoritm PID + setpoint + flag activ
├── joystick.h / .cpp       KY-023, eveniment-driven (debounce + auto-repeat)
├── meniu.h / .cpp          meniu LCD 20x4 I2C
└── grafic.h / .cpp         TFT ILI9341, grafic timp real
```

---

## 2. Hardware necesar

| Componentă | Detaliu |
|------------|---------|
| Microcontroller | Arduino Mega 2560 |
| Motor DC | cu encoder în cuadratură (canal A + B) |
| Driver motor | L298N |
| Display grafic | TFT 2.4" / 2.8" ILI9341 SPI (320×240) |
| Display meniu | LCD 20×4 cu modul I2C (PCF8574) |
| Joystick | KY-023 (analog dual-axis + buton) |
| Alimentare motor | 9–12 V DC (sursă externă) |
| Alimentare logică | USB / 5 V |

---

## 3. Conexiuni — pin cu pin

> **Atenție:** GND-urile tuturor surselor de alimentare trebuie legate la **un GND comun** cu Mega-ul. Dacă uitați asta, motorul nu va răspunde corect și pot apărea citiri eronate la encoder.

### 3.1 Motor DC + L298N

| L298N | Mega | Observație |
|-------|------|------------|
| ENA   | **D5** | PWM hardware |
| IN1   | **D6** | digital |
| IN2   | **D7** | digital |
| OUT1  | terminal motor + | — |
| OUT2  | terminal motor − | — |
| VCC (12V) | sursă externă + | NU de la Arduino |
| GND   | GND comun (Mega + sursă) | obligatoriu |
| +5V (logic) | poate fi lăsat NC dacă jumper-ul 5V-EN e pus pe L298N | — |

### 3.2 Encoder

| Encoder | Mega | Observație |
|---------|------|------------|
| Canal A | **D18** | INT3 — declanșează întreruperea |
| Canal B | **D19** | citit în ISR |
| VCC     | 5 V | |
| GND     | GND | |

### 3.3 TFT ILI9341 (SPI hardware)

| TFT  | Mega  | Observație |
|------|-------|------------|
| SCK  | **D52** | SPI hardware Mega — fix |
| MOSI | **D51** | SPI hardware Mega — fix |
| MISO | **D50** | poate fi NC dacă nu folosești touch/SD |
| CS   | **D10** | |
| DC   | **D8**  | |
| RST  | **D9**  | |
| VCC  | 3.3 V *sau* 5 V (vezi modulul tău) | majoritatea modulelor au regulator pe board, deci 5 V e ok |
| LED  | 3.3 V prin rezistor 100 Ω, sau direct la 3.3 V dacă are regulator | |
| GND  | GND | |

### 3.4 LCD 20×4 I2C

| LCD I2C | Mega | Observație |
|---------|------|------------|
| SDA | **D20** | I2C hardware Mega |
| SCL | **D21** | I2C hardware Mega |
| VCC | 5 V | |
| GND | GND | |

**Adresa I2C** — în `config.h` e setată `0x27`. Dacă LCD-ul rămâne negru sau plin de pătrate, înseamnă probabil că modulul tău are adresa `0x3F` — modifică `LCD_I2C_ADDR` în `config.h`. Poți scana adresele I2C cu un sketch de I2C scanner dacă nu ești sigur.

### 3.5 Joystick KY-023

| Joystick | Mega | Observație |
|----------|------|------------|
| GND | GND | |
| +5V | 5 V | |
| VRx | **A0** | axa orizontală (stânga/dreapta) |
| VRy | **A1** | axa verticală (sus/jos) |
| SW  | **D22** | butonul (pin digital obișnuit, **NU** pin de întrerupere) |

> Butonul e citit cu `INPUT_PULLUP`. Nu adăuga rezistor extern de pull-up.

### 3.6 Alimentare — schemă globală

```
        Sursă 12V
          │  │
          + -
          │  │
       L298N │
   (motor) │  │
          OUT1, OUT2 -> motor DC
                │
                └── GND comun ────── Mega GND ────── 5V (logic) ─── LCD + Joystick + Encoder VCC
                                                            │
                                                            └──── 3.3V ─── TFT (dacă modulul e 3.3V)
```

---

## 4. Biblioteci necesare

Instalează din Arduino IDE → Library Manager:

| Bibliotecă | Caută după |
|------------|------------|
| Adafruit GFX Library | „Adafruit GFX" |
| Adafruit ILI9341 | „Adafruit ILI9341" |
| LiquidCrystal_I2C | „LiquidCrystal I2C" de Frank de Brabander |

Bibliotecile `Wire`, `SPI` și `util/atomic.h` sunt incluse implicit în Arduino IDE.

---

## 5. Cum se folosește

### La pornire
- LCD-ul afișează parametrii (Kp, Ki, Kd, SP) și **[STOP]** pe linia 4.
- TFT-ul afișează cadrul de grafic, gol.
- Motorul **nu** se mișcă — PID-ul e oprit până când îl pornești manual.

### Controlul cu joystick

| Acțiune | Efect |
|---------|-------|
| Stânga / Dreapta | comută între Kp → Ki → Kd → SP → Kp ... |
| Sus / Jos | crește / scade valoarea selectată (auto-repeat după 350 ms) |
| Apăsare scurtă pe stick | clipește cursorul `>` (doar feedback vizual) |
| **Apăsare lungă** (~1 sec) | toggle **START / STOP** PID |

### Pași tipici
1. Pornește placa.
2. Cu stânga/dreapta navighezi la **SP**. Cu sus/jos îl setezi la valoarea dorită.
3. Verifici / ajustezi Kp, Ki, Kd.
4. Ții apăsat pe joystick ~1 secundă → PID-ul pornește, motorul începe să urmărească setpoint-ul, LCD-ul arată **[RUN]**, graficul TFT începe să deseneze.
5. Poți modifica orice parametru și în timpul rulării — modificările intră imediat în efect.
6. Apasă lung din nou ca să oprești.

### Pași per acțiune

| Parametru | Pas | Limite |
|-----------|-----|--------|
| Kp | 0.01 | 0.00 .. 10.00 |
| Ki | 0.01 | 0.00 .. 1.00 |
| Kd | 0.01 | 0.00 .. 5.00 |
| SP | 10 | −2000 .. 2000 |

---

## 6. Ce afișează TFT-ul

- **Verde** — poziția curentă (ticks encoder)
- **Galben** — setpoint
- **Roșu** — eroarea (SP − Poz), pe axa secundară ±400
- **Bara de jos** — Kp / Ki / Kd / SP / Poz / Err / PWM, actualizate live

Graficul scrollează ca un osciloscop: o linie gri arată unde se va scrie următorul punct.

---

## 7. Telemetrie pe Serial Monitor

**Baud: 9600**

La fiecare 250 ms se trimite:
```
State: RUN | SP: 850 | Pos: 873 | Err: -23 | PWM: 72 | Dir: -1
```

Util pentru înregistrare de date pentru lucrarea de licență (poți copia în Excel sau folosi Serial Plotter).

---

## 8. Parametri impliciți (în `config.h`)

| Parametru | Valoare |
|-----------|---------|
| Kp | 0.80 |
| Ki | 0.02 |
| Kd | 0.10 |
| Setpoint | 850 ticks |
| Deadband | ±10 ticks |
| PWM minim | 70 / 255 |
| Loop delay | 20 ms |
| Update grafic | la 100 ms |
| Update serial | la 250 ms |
| Update LCD live | la 200 ms |

---

## 9. Diagnoză — ce să verifici dacă ceva nu merge

| Simptom | Cauză probabilă |
|---------|------------------|
| LCD rămâne negru / cu pătrate | adresă I2C greșită — schimbă `LCD_I2C_ADDR` din `0x27` în `0x3F` |
| Motorul nu se mișcă deloc | nu ai ținut apăsat 1 sec (e încă în STOP), sau lipsește GND comun cu sursa de 12 V |
| Motorul merge într-o singură direcție | inversează firele OUT1/OUT2 de la motor, sau inversează semnele în `motorSet()` |
| Encoder numără în direcție greșită | inversează A și B (D18 ↔ D19), sau inversează `++` / `--` în `encoder.cpp` |
| Encoder nu numără deloc | verifică alimentarea encoderului (5 V), verifică că A e pe D18 (pin de întrerupere) |
| Joystick-ul se mișcă pe direcția greșită | inversează semnele în `dirToEvent` din `joystick.cpp`, sau swap-uiește VRx ↔ VRy |
| Joystick-ul „derivă" (acțiuni fără să-l atingi) | crește dead-band-ul din `citesteDirectia` (acum 100 din 512) |
| Motor pornește brusc la START | normal pentru un PID cu integral mare — `pidReset()` se cheamă la START, deci nu ar trebui; verifică dacă setpoint-ul e foarte departe de poziția curentă |

---

## 10. Idei de extindere pentru lucrarea de licență

- Salvare parametri în EEPROM, încărcare la pornire
- Înregistrare date pe SD card (CS = D53)
- Comunicație Bluetooth (HC-05) pentru monitorizare pe PC
- A patra curbă pe grafic: viteză (derivata poziției)
- Auto-tuning Ziegler-Nichols
- Control cascadă: viteză internă, poziție externă
