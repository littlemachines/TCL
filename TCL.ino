const byte segPins[7] = {3, 4, 5, 6, 7, 8, 12};

const byte digitPins[4] = {11, 13, A1, A0};
const byte decimalPointPin = 10;

const byte motorPwmPin = 9;
const byte tachPin = 2;

const byte rinseButtonPin = A2;
const byte spinButtonPin = A3;
const byte temperatureButtonPin = A4;
const byte steamButtonPin = A5;
const byte startButtonPin = 1;

const byte encoderClkPin = 30;
const byte encoderDtPin = 31;

const unsigned long buttonDisplayTime = 2500UL;
const unsigned long temperatureHoldTime = 700UL;
const unsigned long programDisplayTime = 1000UL;
const unsigned long encoderDebounce = 80UL;

const byte numbers[10][7] = {
  {1,1,1,1,1,1,0},
  {0,1,1,0,0,0,0},
  {1,1,0,1,1,0,1},
  {1,1,1,1,0,0,1},
  {0,1,1,0,0,1,1},
  {1,0,1,1,0,1,1},
  {1,0,1,1,1,1,1},
  {1,1,1,0,0,0,0},
  {1,1,1,1,1,1,1},
  {1,1,1,1,0,1,1}
};

const byte seg_E[7]    = {1,0,0,1,1,1,1};
const byte seg_n[7]    = {0,0,1,0,1,0,1};
const byte seg_d[7]    = {0,1,1,1,1,0,1};
const byte seg_H[7]    = {0,1,1,0,1,1,1};
const byte seg_dash[7] = {0,0,0,0,0,0,1};

// ---------------- RPM ----------------

const byte pulsesPerRevolution = 2;

volatile unsigned long lastPulseTime = 0;
volatile unsigned long pulsePeriod = 0;

void tachISR() {
  unsigned long now = micros();

  if (lastPulseTime != 0) {
    pulsePeriod = now - lastPulseTime;
  }

  lastPulseTime = now;
}

unsigned int readRPM() {
  unsigned long period;
  unsigned long lastPulse;

  noInterrupts();
  period = pulsePeriod;
  lastPulse = lastPulseTime;
  interrupts();

  if (period == 0) return 0;
  if ((micros() - lastPulse) > 2000000UL) return 0;

  unsigned long rpm =
    60000000UL / (period * pulsesPerRevolution);

  if (rpm > 9999) rpm = 9999;

  return (unsigned int)rpm;
}

// ---------------- SPIN ----------------

const int spinOptionsDefault[6] = {900, 1200, 1400, 0, 500, 700};
const int spinOptionsLimited[4] = {0, 500, 700, 900};
const int spinOptionsRinse[5] = {0, 500, 700, 900, 1200};
const int spinOptionsWool[3] = {0, 500, 700};

// 0 = програма 1, 1 = програма 2, 2 = shirts, 3 = 20'c,
// 4 = express 15', 5 = rinse, 6 = spin + drain, 7 = drum clean,
// 8 = wool, 9 = eco 40-60, 10 = down jacket, 11 = underwear,
// 12 = bed linen, 13 = baby, 14 = intensive
byte programIndex = 0;

// При стартиране машината е в позиция "off" (преди програма 1).
bool offMode = true;

// Избраната скорост се пази отделно за всяка програма.
byte spinIndexByProgram[15] = {
  0, 0, 2, 2, 2, 3, 3, 0, 1, 0, 2, 2, 3, 3, 3
};

byte spinOptionCount() {
  if (programIndex >= 12) return 5;
  if (programIndex == 11) return 4;
  if (programIndex == 10) return 4;
  if (programIndex == 9) return 1;
  if (programIndex == 8) return 3;
  if (programIndex == 7) return 1;
  if (programIndex >= 5) return 5;
  return (programIndex >= 2) ? 4 : 6;
}

int currentSpin() {
  if (programIndex >= 12) {
    return spinOptionsRinse[spinIndexByProgram[programIndex]];
  }
  if (programIndex == 11 || programIndex == 10) {
    return spinOptionsLimited[spinIndexByProgram[programIndex]];
  }
  if (programIndex == 9) return 1400;  // фиксиран
  if (programIndex == 8) {
    return spinOptionsWool[spinIndexByProgram[8]];
  }
  if (programIndex == 7) return 700;  // фиксиран
  if (programIndex >= 5) {
    return spinOptionsRinse[spinIndexByProgram[programIndex]];
  }
  if (programIndex >= 2) {
    return spinOptionsLimited[spinIndexByProgram[programIndex]];
  }
  return spinOptionsDefault[spinIndexByProgram[programIndex]];
}

int allowedMaxForSpin(int spin) {
  if (spin == 500) return 500;
  if (spin == 700) return 650;
  if (spin == 900) return 850;
  if (spin == 1200) return 1120;
  if (spin == 1400) return 1320;
  return 0;
}

int runAllowedMax = 850;

int clampTarget(int target) {
  if (runAllowedMax <= 0) return target;
  if (target > runAllowedMax) return runAllowedMax;
  return target;
}

// ---------------- RINSE ----------------

// Избраният брой се пази отделно за всяка програма.
byte rinseCountByProgram[15] = {
  2, 2, 2, 2, 2, 1, 0, 1, 2, 2, 3, 3, 3, 3, 2
};

byte rinseOptionCount() {
  if (programIndex == 6 || programIndex == 7 || programIndex == 9) {
    return 1;  // 6 = без, 7/9 = фиксирано
  }
  if (programIndex == 8 || programIndex == 10 ||
      programIndex == 11 || programIndex == 12 ||
      programIndex == 13 || programIndex == 14) {
    return 7;
  }
  return (programIndex >= 3) ? 5 : 7;  // --, 1, 2, 3, 4
}

byte currentRinseCount() {
  return rinseCountByProgram[programIndex];
}

int rinseStepMinutes() {
  if (programIndex == 4) return 3;   // express 15': +3 на ринсе
  if (programIndex == 8) return 10;  // wool: +10 на ринсе
  return 12;
}

int rinseTimeOffset() {
  if (programIndex == 6 || programIndex == 7) return 0;

  if (programIndex == 10) {
    // down jacket: базата е при ринсе 3, всяко следващо добавя 14.
    return ((int)currentRinseCount() - 3) * 14;
  }

  if (programIndex == 11) {
    // underwear: базата е при ринсе 3, всяко следващо добавя 12.
    return ((int)currentRinseCount() - 3) * 12;
  }

  if (programIndex == 13) {
    // baby: базата е при ринсе 3, всяко следващо добавя 14.
    return ((int)currentRinseCount() - 3) * 14;
  }

  if (programIndex == 5) {
    // rinse: -- маха 5 минути, а 1 е базата (13 мин).
    // 2, 3 и 4 добавят по 12.
    if (currentRinseCount() == 0) return -5;
    return ((int)currentRinseCount() - 1) * 12;
  }

  return ((int)currentRinseCount() - 2) * rinseStepMinutes();
}

// ---------------- PROGRAMS / TEMPERATURE ----------------

// 0 означава "--"
const int temperatureOptionsDefault[5] = {0, 20, 30, 40, 60};
const int temperatureOptions20c[3] = {0, 20, 30};
const int temperatureOptionsExpress[4] = {0, 20, 30, 40};
const int temperatureOptionsWool[4] = {0, 20, 30, 40};
const int temperatureOptionsDownJacket[4] = {0, 20, 30, 40};
const int temperatureOptionsBaby[6] = {0, 20, 30, 40, 60, 85};
const int temperatureOptionsIntensive[2] = {60, 85};

const int temperatureOffsets1[5] = {-10, -5, 0, 10, 20};
const int temperatureOffsets2[5] = {-15, -10, -5, 10, 20};
const int temperatureOffsetsShirts[5] = {-10, -5, 0, 10, 20};
const int temperatureOffsets20c[3] = {0, 0, 5};
const int temperatureOffsetsExpress[4] = {0, 0, 8, 18};
const int temperatureOffsetsWool[4] = {0, 0, 0, 10};
const int temperatureOffsetsDownJacket[4] = {-10, 0, 0, 0};
const int temperatureOffsetsUnderwear[5] = {0, 0, 0, 0, 10};
const int temperatureOffsetsBaby[6] = {-10, 0, 0, 0, 10, 50};
const int temperatureOffsetsIntensive[2] = {-30, 0};

// 0 = програма 1, 1 = програма 2, 2 = shirts, 3 = 20'c,
// 4 = express 15', 5 = rinse, 6 = spin + drain, 7 = drum clean,
// 8 = wool, 9 = eco 40-60, 10 = down jacket, 11 = underwear,
// 12 = bed linen, 13 = baby, 14 = intensive
byte temperatureIndexByProgram[15] = {
  2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 3, 3, 2, 3, 1
};

byte temperatureOptionCount() {
  if (programIndex == 3) return 3;
  if (programIndex == 4 || programIndex == 8 || programIndex == 10) return 4;
  if (programIndex == 14) return 2;
  if (programIndex == 13) return 6;
  if (programIndex == 11 || programIndex == 12) return 5;
  if (programIndex >= 5) return 1;
  return 5;
}

int currentTemperature() {
  if (programIndex == 3) {
    return temperatureOptions20c[temperatureIndexByProgram[3]];
  }
  if (programIndex == 4) {
    return temperatureOptionsExpress[temperatureIndexByProgram[4]];
  }
  if (programIndex == 8) {
    return temperatureOptionsWool[temperatureIndexByProgram[8]];
  }
  if (programIndex == 10) {
    return temperatureOptionsDownJacket[temperatureIndexByProgram[10]];
  }
  if (programIndex == 13) {
    return temperatureOptionsBaby[temperatureIndexByProgram[13]];
  }
  if (programIndex == 14) {
    return temperatureOptionsIntensive[temperatureIndexByProgram[14]];
  }
  if (programIndex == 11 || programIndex == 12) {
    return temperatureOptionsDefault[temperatureIndexByProgram[programIndex]];
  }
  if (programIndex == 7) return 85;  // фиксирана
  if (programIndex == 9) return 40;  // фиксирана
  if (programIndex >= 5) return 0;
  return temperatureOptionsDefault[temperatureIndexByProgram[programIndex]];
}

int currentTemperatureOffset() {
  if (programIndex == 0) {
    return temperatureOffsets1[temperatureIndexByProgram[0]];
  }
  if (programIndex == 1) {
    return temperatureOffsets2[temperatureIndexByProgram[1]];
  }
  if (programIndex == 2) {
    return temperatureOffsetsShirts[temperatureIndexByProgram[2]];
  }
  if (programIndex == 3) {
    return temperatureOffsets20c[temperatureIndexByProgram[3]];
  }
  if (programIndex == 4) {
    return temperatureOffsetsExpress[temperatureIndexByProgram[4]];
  }
  if (programIndex == 8) {
    return temperatureOffsetsWool[temperatureIndexByProgram[8]];
  }
  if (programIndex == 10) {
    return temperatureOffsetsDownJacket[temperatureIndexByProgram[10]];
  }
  if (programIndex == 11) {
    return temperatureOffsetsUnderwear[temperatureIndexByProgram[11]];
  }
  if (programIndex == 12) {
    return temperatureOffsets1[temperatureIndexByProgram[12]];
  }
  if (programIndex == 13) {
    return temperatureOffsetsBaby[temperatureIndexByProgram[13]];
  }
  if (programIndex == 14) {
    return temperatureOffsetsIntensive[temperatureIndexByProgram[14]];
  }
  return 0;  // rinse / spin + drain / drum clean: без температура
}

bool steamSupported() {
  return programIndex < 2 ||
    programIndex == 4 ||
    programIndex == 10 ||
    programIndex == 11 ||
    programIndex == 12 ||
    programIndex == 13;
}

int spinTimeBonus() {
  int sp = currentSpin();

  if (programIndex == 4 && sp == 900) return 1;
  if (programIndex == 5 && sp == 1200) return 1;

  if (programIndex == 6) {
    if (sp == 0) return -6;  // "--" маха 6 минути
    if (sp == 1200) return 1;
  }

  return 0;
}

int totalProgramMinutes(bool withSteam) {
  int base;
  int steamExtra = 0;

  if (programIndex == 14) {
    base = 127;  // intensive: 2 часа и 7 минути
  } else if (programIndex == 13) {
    base = 83;  // baby: 1 час и 23 минути
    steamExtra = withSteam ? 24 : 0;
  } else if (programIndex == 12) {
    base = withSteam ? 81 : 57;  // bed linen: като cotton
  } else if (programIndex == 11) {
    base = 77;  // underwear: 1 час и 17 минути
    steamExtra = withSteam ? 24 : 0;
  } else if (programIndex == 10) {
    base = 103;  // down jacket: 1 час и 43 минути
    steamExtra = withSteam ? 24 : 0;
  } else if (programIndex == 9) {
    base = 183;  // eco 40-60: 3 часа и 3 минути
  } else if (programIndex == 8) {
    base = 50;  // wool
  } else if (programIndex == 7) {
    base = 135;  // drum clean: 2 часа и 15 минути
  } else if (programIndex == 6) {
    base = 8;  // spin + drain
  } else if (programIndex == 5) {
    base = 13;  // rinse
  } else if (programIndex == 4) {
    base = 15;  // express 15'
    steamExtra = withSteam ? 24 : 0;
  } else if (programIndex == 3) {
    base = 39;  // 20'c
  } else if (programIndex == 2) {
    base = 55;  // shirts: 0.55
  } else {
    base = withSteam ? 81 : 57;
  }

  return base + steamExtra + spinTimeBonus() +
    rinseTimeOffset() + currentTemperatureOffset();
}

// ---------------- PROGRAM / COUNTDOWN ----------------

bool running = false;
bool programEnded = false;
bool runWithSteam = false;

int runStartTotalMinutes = 0;
unsigned long programStartMs = 0;
int remainingMinutes = 0;

void updateCountdown() {
  if (!running) return;

  unsigned long elapsedMin =
    (millis() - programStartMs) / 60000UL;

  int rem = runStartTotalMinutes - (int)elapsedMin;

  if (rem < 1) rem = 1;

  remainingMinutes = rem;
}

// ---------------- DISPLAY ----------------

unsigned int displayedRPM = 0;

enum DisplayMode {
  DISPLAY_RPM,
  DISPLAY_RINSE,
  DISPLAY_SPIN,
  DISPLAY_PROGRAM,
  DISPLAY_TEMPERATURE_SETTING,
  DISPLAY_TEMPERATURE_057,
  DISPLAY_STEAM,
  DISPLAY_RPM_TEMPERATURE_HOLD,
  DISPLAY_END
};

DisplayMode displayMode = DISPLAY_TEMPERATURE_057;
unsigned long displayModeStarted = 0;

bool rinseButtonWasPressed = false;
bool spinButtonWasPressed = false;
bool temperatureButtonWasPressed = false;
bool steamButtonWasPressed = false;
bool startButtonWasPressed = false;

bool temperatureButtonHoldHandled = false;
bool temperatureRPMViewEnabled = false;
bool steamEnabled = false;

unsigned long temperatureButtonPressedAt = 0;

// Time delay (отложен старт).
bool timeDelayMode = false;
int timeDelayHours = -1;        // -1 = "--"
bool delayActive = false;
unsigned long delayEndMs = 0;

unsigned long rinseButtonPressedAt = 0;
bool rinseButtonHoldHandled = false;

const byte blankDigit = 255;
const byte dashDigit = 254;
const byte letterE = 253;
const byte letterN = 252;
const byte letterD = 251;
const byte letterH = 250;

void showBaseScreen() {
  if (programEnded) {
    displayMode = DISPLAY_END;
    return;
  }

  if (running) {
    displayMode = runWithSteam ?
      DISPLAY_STEAM : DISPLAY_TEMPERATURE_057;
    return;
  }

  displayMode = steamEnabled ?
    DISPLAY_STEAM : DISPLAY_TEMPERATURE_057;
}

void setSegments(byte number) {
  const byte* pat = nullptr;

  if (number <= 9) {
    for (byte s = 0; s < 7; s++) {
      digitalWrite(
        segPins[s],
        numbers[number][s] ? HIGH : LOW
      );
    }
    return;
  }

  if (number == dashDigit) pat = seg_dash;
  else if (number == letterE) pat = seg_E;
  else if (number == letterN) pat = seg_n;
  else if (number == letterD) pat = seg_d;
  else if (number == letterH) pat = seg_H;

  if (pat != nullptr) {
    for (byte s = 0; s < 7; s++) {
      digitalWrite(
        segPins[s],
        pat[s] ? HIGH : LOW
      );
    }
  } else {
    for (byte s = 0; s < 7; s++) {
      digitalWrite(segPins[s], LOW);
    }
  }
}

void showDigit(byte digit, byte number, bool decimalPoint) {
  for (byte i = 0; i < 4; i++) {
    digitalWrite(digitPins[i], HIGH);
  }

  setSegments(number);

  digitalWrite(
    decimalPointPin,
    decimalPoint ? HIGH : LOW
  );

  digitalWrite(digitPins[digit], LOW);
}

// При излизане от "off" показва последователно:
// 1. -> 1.8. -> 1.8.8. -> 1.8.8.8.
void playStartupAnimation() {
  for (byte step = 1; step <= 4; step++) {
    unsigned long start = millis();

    while (millis() - start < 333) {
      byte digits[4] = {
        blankDigit, blankDigit, blankDigit, blankDigit
      };

      bool decimalPoints[4] = {
        false, false, false, false
      };

      for (byte i = 0; i < step; i++) {
        digits[i] = (i == 0) ? 1 : 8;
        decimalPoints[i] = true;
      }

      for (byte d = 0; d < 4; d++) {
        showDigit(d, digits[d], decimalPoints[d]);
        delayMicroseconds(1500);
      }
    }
  }
}

// При влизане в "off" от програма показва последователно:
// 1.8.8.8. -> 1.8.8. -> 1.8. -> 1.
void playShutdownAnimation() {
  for (byte step = 4; step >= 1; step--) {
    unsigned long start = millis();

    while (millis() - start < 333) {
      byte digits[4] = {
        blankDigit, blankDigit, blankDigit, blankDigit
      };

      bool decimalPoints[4] = {
        false, false, false, false
      };

      for (byte i = 0; i < step; i++) {
        digits[i] = (i == 0) ? 1 : 8;
        decimalPoints[i] = true;
      }

      for (byte d = 0; d < 4; d++) {
        showDigit(d, digits[d], decimalPoints[d]);
        delayMicroseconds(1500);
      }
    }
  }
}

void fillTimeDigits(
  int total,
  byte digits[4],
  bool decimalPoints[4]
) {
  if (total < 0) total = 0;

  if (total >= 60) {
    int h = total / 60;
    int m = total % 60;

    if (h > 9) h = 9;

    digits[0] = blankDigit;
    digits[1] = (byte)h;
    digits[2] = (byte)(m / 10);
    digits[3] = (byte)(m % 10);

    decimalPoints[1] = true;
  } else {
    digits[0] = blankDigit;
    digits[1] = 0;
    digits[2] = (byte)(total / 10);
    digits[3] = (byte)(total % 10);

    decimalPoints[1] = true;
  }
}

void fillCountdownDigits(
  byte digits[4],
  bool decimalPoints[4]
) {
  int total = remainingMinutes;
  if (total < 1) total = 1;

  fillTimeDigits(total, digits, decimalPoints);
}

// hours < 0 означава "--".
void fillDelayDigits(
  int hours,
  byte digits[4],
  bool decimalPoints[4]
) {
  if (hours < 0) {
    digits[2] = dashDigit;
    digits[3] = dashDigit;
  } else if (hours >= 10) {
    digits[1] = (byte)(hours / 10);
    digits[2] = (byte)(hours % 10);
    digits[3] = letterH;
  } else {
    digits[2] = (byte)hours;
    digits[3] = letterH;
  }
}

bool isSteamDotActive() {
  return running ? runWithSteam : steamEnabled;
}

void refreshDisplay() {

  if (offMode) {
    for (byte digit = 0; digit < 4; digit++) {
      showDigit(digit, blankDigit, false);
      delayMicroseconds(1500);
    }
    return;
  }

  bool steamDot = isSteamDotActive();

  // Активен отложен старт: показва оставащите часове.
  if (delayActive) {
    unsigned long now = millis();
    unsigned long remainingMs =
      (delayEndMs > now) ? (delayEndMs - now) : 0;

    int hoursLeft =
      (int)((remainingMs + 3599999UL) / 3600000UL);
    if (hoursLeft > 24) hoursLeft = 24;

    byte digits[4] = {
      blankDigit, blankDigit, blankDigit, blankDigit
    };

    bool decimalPoints[4] = {
      steamDot, false, true, false
    };

    fillDelayDigits(hoursLeft, digits, decimalPoints);

    for (byte digit = 0; digit < 4; digit++) {
      showDigit(digit, digits[digit], decimalPoints[digit]);
      delayMicroseconds(1500);
    }
    return;
  }

  // Режим за настройка на отложен старт.
  if (timeDelayMode) {
    byte digits[4] = {
      blankDigit, blankDigit, blankDigit, blankDigit
    };

    bool decimalPoints[4] = {
      steamDot, false, true, false
    };

    fillDelayDigits(timeDelayHours, digits, decimalPoints);

    for (byte digit = 0; digit < 4; digit++) {
      showDigit(digit, digits[digit], decimalPoints[digit]);
      delayMicroseconds(1500);
    }
    return;
  }

  // RPM екранът има приоритет и по време на работа.
  // Четем RPM при всяко опресняване на дисплея.
  if (running && !programEnded &&
      temperatureRPMViewEnabled) {

    displayedRPM = readRPM();

    byte digits[4] = {
      blankDigit, blankDigit, blankDigit, blankDigit
    };

    bool decimalPoints[4] = {
      steamDot, false, false, false
    };

    if (displayedRPM >= 1000) {
      digits[0] = displayedRPM / 1000;
    }

    digits[1] = (displayedRPM / 100) % 10;
    digits[2] = (displayedRPM / 10) % 10;
    digits[3] = displayedRPM % 10;

    for (byte digit = 0; digit < 4; digit++) {
      showDigit(digit, digits[digit], decimalPoints[digit]);
      delayMicroseconds(1500);
    }

    return;
  }

  // Countdown по време на работа.
  if (running && !programEnded &&
      !temperatureRPMViewEnabled) {

    updateCountdown();

    byte digits[4] = {
      blankDigit, blankDigit, blankDigit, blankDigit
    };

    bool decimalPoints[4] = {
      steamDot, false, false, false
    };

    fillCountdownDigits(digits, decimalPoints);

    for (byte digit = 0; digit < 4; digit++) {
      showDigit(
        digit,
        digits[digit],
        decimalPoints[digit]
      );

      delayMicroseconds(1500);
    }

    return;
  }

  byte digits[4] = {
    blankDigit, blankDigit, blankDigit, blankDigit
  };

  bool decimalPoints[4] = {
    steamDot, false, false, false
  };

  switch (displayMode) {

    case DISPLAY_RINSE:
      if (currentRinseCount() == 0) {
        digits[2] = dashDigit;
        digits[3] = dashDigit;
      } else {
        digits[2] = currentRinseCount();
      }
      break;

    case DISPLAY_PROGRAM: {
      byte p = programIndex + 1;

      if (p >= 10) {
        digits[2] = p / 10;
        digits[3] = p % 10;
      } else {
        digits[3] = p;
      }
      break;
    }

    case DISPLAY_SPIN: {
      int sp = currentSpin();

      if (sp == 0) {
        digits[2] = dashDigit;
        digits[3] = dashDigit;
      } else if (sp >= 1000) {
        digits[0] = sp / 1000;
        digits[1] = (sp / 100) % 10;
        digits[2] = (sp / 10) % 10;
        digits[3] = sp % 10;
      } else {
        digits[1] = (sp / 100) % 10;
        digits[2] = (sp / 10) % 10;
        digits[3] = sp % 10;
      }

      break;
    }

    case DISPLAY_TEMPERATURE_SETTING: {
      int t = currentTemperature();

      if (t == 0) {
        digits[2] = dashDigit;
        digits[3] = dashDigit;
      } else {
        digits[2] = (byte)(t / 10);
        digits[3] = (byte)(t % 10);
      }

      break;
    }

    case DISPLAY_TEMPERATURE_057:
      fillTimeDigits(
        totalProgramMinutes(false),
        digits,
        decimalPoints
      );
      break;

    case DISPLAY_STEAM:
      fillTimeDigits(
        totalProgramMinutes(true),
        digits,
        decimalPoints
      );
      break;

    case DISPLAY_END:
      digits[1] = letterE;
      digits[2] = letterN;
      digits[3] = letterD;
      break;

    case DISPLAY_RPM_TEMPERATURE_HOLD:
    case DISPLAY_RPM:
    default:
      if (displayedRPM >= 1000) {
        digits[0] = displayedRPM / 1000;
      }

      digits[1] = (displayedRPM / 100) % 10;
      digits[2] = (displayedRPM / 10) % 10;
      digits[3] = displayedRPM % 10;
      break;
  }

  for (byte digit = 0; digit < 4; digit++) {
    showDigit(
      digit,
      digits[digit],
      decimalPoints[digit]
    );

    delayMicroseconds(1500);
  }
}

// ---------------- TEMP BUTTON DURING RUN ----------------

// Тази функция се извиква във всички блокиращи цикли.
// Задържане 700 ms превключва между RPM и countdown.
void checkTemperatureHoldDuringRun() {
  static bool wasPressed = false;
  static bool holdHandled = false;
  static unsigned long pressedAt = 0;

  bool pressed =
    (digitalRead(temperatureButtonPin) == LOW);

  if (pressed && !wasPressed) {
    pressedAt = millis();
    holdHandled = false;
  }

  if (pressed && !holdHandled &&
      millis() - pressedAt >= temperatureHoldTime) {

    temperatureRPMViewEnabled =
      !temperatureRPMViewEnabled;

    holdHandled = true;
  }

  if (!pressed) {
    holdHandled = false;
  }

  wasPressed = pressed;
}

// ---------------- MOTOR PWM 25 kHz ----------------

int currentDuty = 0;

void setupMotorPWM25kHz() {
  pinMode(motorPwmPin, OUTPUT);

  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;

  ICR1 = 320;
  OCR1A = 0;

  TCCR1A = (1 << COM1A1) | (1 << WGM11);
  TCCR1B = (1 << WGM13) | (1 << CS10);
}

void setMotor(int duty) {
  if (duty < 0) duty = 0;
  if (duty > 255) duty = 255;

  currentDuty = duty;

  OCR1A = ((unsigned int)duty * 320UL) / 255UL;
}

void waitWithDisplay(unsigned long ms) {
  unsigned long start = millis();

  while (millis() - start < ms) {
    checkTemperatureHoldDuringRun();
    refreshDisplay();
  }
}

// ---------------- RPM CONTROL ----------------

void holdRPM(int targetReq, unsigned long durationMs) {
  int target = clampTarget(targetReq);

  if (runAllowedMax > 0 && target > runAllowedMax) {
    target = runAllowedMax;
  }

  if (target <= 0) {
    setMotor(0);
    waitWithDisplay(durationMs);
    return;
  }

  if (currentDuty < 10) {
    int guess = map(target, 0, 1320, 25, 255);

    if (guess < 15) guess = 15;
    if (guess > 255) guess = 255;

    setMotor(guess);
  }

  unsigned long start = millis();
  unsigned long lastAdj = 0;
  unsigned long lastRpmSample = 0;

  unsigned int rpm = readRPM();

  while (millis() - start < durationMs) {
    checkTemperatureHoldDuringRun();
    refreshDisplay();

    unsigned long now = millis();

    if (now - lastRpmSample >= 400) {
      lastRpmSample = now;
      rpm = readRPM();
      displayedRPM = rpm;
    }

    if (now - lastAdj >= 500) {
      lastAdj = now;

      int err = (int)target - (int)rpm;

      if (err > 2) {
        int step = err / 8 + 1;
        if (step > 12) step = 12;
        setMotor(currentDuty + step);
      } else if (err < -2) {
        int step = (-err) / 8 + 1;
        if (step > 12) step = 12;
        setMotor(currentDuty - step);
      }

      if (runAllowedMax > 0 &&
          (int)rpm > runAllowedMax) {
        setMotor(currentDuty - 10);
      }

      if (runAllowedMax > 0 &&
          (int)rpm > target + 15) {
        setMotor(currentDuty - 5);
      }
    }
  }
}

void rampUpTo(int targetReq) {
  int target = clampTarget(targetReq);
  if (target <= 0) return;

  setMotor(255);

  unsigned long lastSample = 0;

  while (true) {
    checkTemperatureHoldDuringRun();
    refreshDisplay();

    unsigned long now = millis();

    if (now - lastSample >= 300) {
      lastSample = now;

      unsigned int rpm = readRPM();
      displayedRPM = rpm;

      if ((int)rpm >= target) break;

      if (runAllowedMax > 0 &&
          (int)rpm > runAllowedMax) {
        setMotor(120);
      } else {
        setMotor(255);
      }
    }
  }
}

void rampDownTo(int targetReq, int minDuty = 13) {
  int target = clampTarget(targetReq);
  if (target < 0) target = 0;

  setMotor(minDuty);

  unsigned long lastSample = 0;

  while (true) {
    checkTemperatureHoldDuringRun();
    refreshDisplay();

    unsigned long now = millis();

    if (now - lastSample >= 300) {
      lastSample = now;

      unsigned int rpm = readRPM();
      displayedRPM = rpm;

      if ((int)rpm <= target) break;

      setMotor(minDuty);
    }
  }
}

void stopMotorFor(unsigned long ms) {
  setMotor(0);
  waitWithDisplay(ms);
}

void finalFullPower90s() {
  int cap = runAllowedMax > 0 ? runAllowedMax : 1320;

  unsigned long start = millis();
  const unsigned long dur = 90000UL;

  setMotor(255);

  unsigned long lastSample = 0;

  while (millis() - start < dur) {
    checkTemperatureHoldDuringRun();
    refreshDisplay();

    unsigned long now = millis();

    if (now - lastSample >= 300) {
      lastSample = now;

      unsigned int rpm = readRPM();
      displayedRPM = rpm;

      if ((int)rpm > cap) {
        int nd = currentDuty - 8;
        if (nd < 0) nd = 0;
        setMotor(nd);
      } else {
        setMotor(255);
      }
    }
  }
}

// ---------------- RUN PROGRAM ----------------

void runProgram() {
  running = true;
  programEnded = false;

  runWithSteam = steamEnabled && steamSupported();

  runStartTotalMinutes = totalProgramMinutes(runWithSteam);
  remainingMinutes = runStartTotalMinutes;

  programStartMs = millis();
  temperatureRPMViewEnabled = false;

  int spin = currentSpin();
  runAllowedMax = allowedMaxForSpin(spin);

  bool noSpin = (spin == 0);

  // Основно пране
  holdRPM(80, 6UL * 60UL * 1000UL);
  holdRPM(50, 28UL * 60UL * 1000UL);

  stopMotorFor(60UL * 1000UL);

  for (byte i = 0; i < currentRinseCount(); i++) {
    holdRPM(50, 11UL * 60UL * 1000UL);
    stopMotorFor(60UL * 1000UL);
  }

  if (!noSpin) {
    holdRPM(80, 30UL * 1000UL);
    holdRPM(90, 30UL * 1000UL);
    holdRPM(100, 30UL * 1000UL);

    rampUpTo(240);
    holdRPM(240, 38UL * 1000UL);

    rampUpTo(400);
    holdRPM(400, 60UL * 1000UL);

    rampDownTo(100, 13);
    holdRPM(100, 30UL * 1000UL);

    rampUpTo(500);
    holdRPM(500, 50UL * 1000UL);

    rampUpTo(650);
    holdRPM(650, 60UL * 1000UL);

    rampUpTo(850);
    holdRPM(850, 3UL * 60UL * 1000UL);

    rampDownTo(100, 13);

    rampUpTo(500);
    holdRPM(500, 6UL * 1000UL);

    rampUpTo(850);
    holdRPM(850, 20UL * 1000UL);

    rampUpTo(1120);
    holdRPM(1120, 60UL * 1000UL);

    finalFullPower90s();

    // Последна фаза: спиране за 1 секунда,
    // после 100% до получаване на TACH импулс.
    setMotor(0);
    waitWithDisplay(1000UL);

    setMotor(255);

    unsigned long lastSample = 0;

    while (true) {
      checkTemperatureHoldDuringRun();
      refreshDisplay();

      unsigned long now = millis();

      if (now - lastSample >= 200) {
        lastSample = now;

        unsigned int rpm = readRPM();
        displayedRPM = rpm;

        if (rpm > 0) break;

        setMotor(255);
      }
    }

    setMotor(0);
  } else {
    setMotor(0);
  }

  running = false;
  programEnded = true;
  remainingMinutes = 1;
  displayMode = DISPLAY_END;
}

// ---------------- ENCODER ----------------

bool encoderLastClk = HIGH;
unsigned long lastEncoderStep = 0;

void setProgram(byte program) {
  if (program > 14) return;

  programIndex = program;

  if (programIndex == 12) {
    // bed linen: при влизане връща своите defaults.
    rinseCountByProgram[12] = 3;
    spinIndexByProgram[12] = 3;         // 900
    temperatureIndexByProgram[12] = 2;  // 30
  }

  if (!steamSupported()) steamEnabled = false;

  displayMode = DISPLAY_PROGRAM;
  displayModeStarted = millis();
}

void setPosition(int pos) {
  if (pos < 0) {
    bool wasOn = !offMode;
    offMode = true;
    running = false;
    programEnded = false;
    timeDelayMode = false;
    delayActive = false;
    timeDelayHours = -1;
    setMotor(0);

    if (wasOn) {
      playShutdownAnimation();
    }
    return;
  }

  bool wasOff = offMode;
  offMode = false;

  setProgram((byte)pos);

  if (wasOff) {
    playStartupAnimation();
    displayMode = DISPLAY_PROGRAM;
    displayModeStarted = millis();
  }
}

// Енкодерът превключва между off и програми 1..15.
void handleEncoder() {
  if (running) return;

  int currentClk = digitalRead(encoderClkPin);
  int currentDt = digitalRead(encoderDtPin);

  if (encoderLastClk == HIGH && currentClk == LOW) {

    unsigned long now = millis();

    if (now - lastEncoderStep < encoderDebounce) {
      encoderLastClk = currentClk;
      return;
    }

    lastEncoderStep = now;

    int pos = offMode ? -1 : (int)programIndex;

    if (currentDt != currentClk) {
      pos++;
      if (pos > 14) pos = -1;
    } else {
      pos--;
      if (pos < -1) pos = 14;
    }

    setPosition(pos);
  }

  encoderLastClk = currentClk;
}

// ---------------- TIME DELAY HELPER ----------------

int getMinDelayHours() {
  bool withSteam = steamEnabled && steamSupported();
  int mins = totalProgramMinutes(withSteam);
  if (mins < 60) return 1;
  return (mins / 60) + 1;
}

// ---------------- BUTTONS ----------------

void checkButtons() {
  bool rinsePressed =
    digitalRead(rinseButtonPin) == LOW;

  bool spinPressed =
    digitalRead(spinButtonPin) == LOW;

  bool temperaturePressed =
    digitalRead(temperatureButtonPin) == LOW;

  bool steamPressed =
    digitalRead(steamButtonPin) == LOW;

  bool startPressed =
    digitalRead(startButtonPin) == LOW;

  if (offMode) {
    startButtonWasPressed = startPressed;
    rinseButtonWasPressed = rinsePressed;
    spinButtonWasPressed = spinPressed;
    temperatureButtonWasPressed = temperaturePressed;
    steamButtonWasPressed = steamPressed;
    return;
  }

  if (startPressed && !startButtonWasPressed) {
    if (delayActive) {
      delayActive = false;
      timeDelayMode = false;
      timeDelayHours = -1;
      showBaseScreen();
    } else if (programEnded) {
      programEnded = false;
      running = false;

      remainingMinutes = totalProgramMinutes(steamEnabled);

      showBaseScreen();
    } else if (!running) {
      if (timeDelayMode && timeDelayHours > 0) {
        delayActive = true;
        timeDelayMode = false;
        delayEndMs = millis() + (unsigned long)timeDelayHours * 3600000UL;
      } else {
        timeDelayMode = false;
        timeDelayHours = -1;
        runProgram();
      }
    }
  }

  startButtonWasPressed = startPressed;

  if (running || delayActive) {
    rinseButtonWasPressed = rinsePressed;
    spinButtonWasPressed = spinPressed;
    temperatureButtonWasPressed = temperaturePressed;
    steamButtonWasPressed = steamPressed;
    return;
  }

  if (programEnded) {
    rinseButtonWasPressed = rinsePressed;
    spinButtonWasPressed = spinPressed;
    temperatureButtonWasPressed = temperaturePressed;
    steamButtonWasPressed = steamPressed;
    return;
  }

  if (rinsePressed && !rinseButtonWasPressed) {
    rinseButtonPressedAt = millis();
    rinseButtonHoldHandled = false;
  }

  if (rinsePressed && !rinseButtonHoldHandled &&
      millis() - rinseButtonPressedAt >= temperatureHoldTime) {
    timeDelayMode = !timeDelayMode;
    timeDelayHours = -1;

    if (!timeDelayMode) {
      showBaseScreen();
    }

    rinseButtonHoldHandled = true;
  }

  if (!rinsePressed && rinseButtonWasPressed && !rinseButtonHoldHandled) {
    if (timeDelayMode) {
      int minH = getMinDelayHours();
      if (minH > 24) minH = 24;

      if (timeDelayHours < 0) {
        timeDelayHours = minH;
      } else if (timeDelayHours < 24) {
        timeDelayHours++;
      } else {
        timeDelayHours = -1;
      }
    } else {
      if (programIndex != 6) {
        if (programIndex != 7 && programIndex != 9 &&
            displayMode == DISPLAY_RINSE &&
            millis() - displayModeStarted < buttonDisplayTime) {
          rinseCountByProgram[programIndex] =
            (rinseCountByProgram[programIndex] + 1) % rinseOptionCount();
        }

        displayMode = DISPLAY_RINSE;
        displayModeStarted = millis();
      }
    }
  }

  if (!timeDelayMode) {
    if (spinPressed && !spinButtonWasPressed) {
      if (displayMode == DISPLAY_SPIN &&
          millis() - displayModeStarted < buttonDisplayTime) {
        spinIndexByProgram[programIndex] =
          (spinIndexByProgram[programIndex] + 1) % spinOptionCount();
      }

      displayMode = DISPLAY_SPIN;
      displayModeStarted = millis();
    }

    if (steamPressed && !steamButtonWasPressed) {
      if (steamSupported()) {
        steamEnabled = !steamEnabled;
        showBaseScreen();
      }
    }

    if (temperaturePressed && !temperatureButtonWasPressed) {
      temperatureButtonPressedAt = millis();
      temperatureButtonHoldHandled = false;
    }

    if (temperaturePressed &&
        !temperatureButtonHoldHandled &&
        millis() - temperatureButtonPressedAt >= temperatureHoldTime) {

      temperatureRPMViewEnabled = !temperatureRPMViewEnabled;

      if (temperatureRPMViewEnabled) {
        displayMode = DISPLAY_RPM_TEMPERATURE_HOLD;
      } else {
        showBaseScreen();
      }

      temperatureButtonHoldHandled = true;
    }

    if (!temperaturePressed &&
        temperatureButtonWasPressed &&
        !temperatureButtonHoldHandled) {

      temperatureRPMViewEnabled = false;

      if (programIndex == 5 || programIndex == 6) {
        showBaseScreen();
      } else {
        if (displayMode == DISPLAY_TEMPERATURE_SETTING &&
            millis() - displayModeStarted < buttonDisplayTime) {
          temperatureIndexByProgram[programIndex] =
            (temperatureIndexByProgram[programIndex] + 1) %
            temperatureOptionCount();
        }

        displayMode = DISPLAY_TEMPERATURE_SETTING;
        displayModeStarted = millis();
      }
    }
  }

  rinseButtonWasPressed = rinsePressed;
  spinButtonWasPressed = spinPressed;
  temperatureButtonWasPressed = temperaturePressed;
  steamButtonWasPressed = steamPressed;
}

void updateDisplayMode() {
  if (running) return;
  if (offMode) return;

  if (displayMode == DISPLAY_PROGRAM &&
      millis() - displayModeStarted >= programDisplayTime) {
    showBaseScreen();
  }

  if (displayMode == DISPLAY_RINSE ||
      displayMode == DISPLAY_SPIN) {

    if (millis() - displayModeStarted >= buttonDisplayTime) {
      showBaseScreen();
    }
  }

  if (displayMode == DISPLAY_TEMPERATURE_SETTING &&
      millis() - displayModeStarted >= buttonDisplayTime) {
    showBaseScreen();
  }
}

// ---------------- SETUP ----------------

void setup() {
  for (byte i = 0; i < 7; i++) {
    pinMode(segPins[i], OUTPUT);
  }

  for (byte i = 0; i < 4; i++) {
    pinMode(digitPins[i], OUTPUT);
  }

  pinMode(decimalPointPin, OUTPUT);
  digitalWrite(decimalPointPin, LOW);

  setupMotorPWM25kHz();
  setMotor(0);

  pinMode(tachPin, INPUT_PULLUP);

  pinMode(rinseButtonPin, INPUT_PULLUP);
  pinMode(spinButtonPin, INPUT_PULLUP);
  pinMode(temperatureButtonPin, INPUT_PULLUP);
  pinMode(steamButtonPin, INPUT_PULLUP);
  pinMode(startButtonPin, INPUT_PULLUP);

  pinMode(encoderClkPin, INPUT_PULLUP);
  pinMode(encoderDtPin, INPUT_PULLUP);

  attachInterrupt(
    digitalPinToInterrupt(tachPin),
    tachISR,
    FALLING
  );
}

// ---------------- LOOP ----------------

unsigned long lastRPMUpdate = 0;

void loop() {
  handleEncoder();
  checkButtons();
  updateDisplayMode();

  if (delayActive && (long)(millis() - delayEndMs) >= 0) {
    delayActive = false;
    timeDelayMode = false;
    timeDelayHours = -1;
    runProgram();
  }

  refreshDisplay();

  if (!running && millis() - lastRPMUpdate >= 1000) {
    lastRPMUpdate = millis();
    displayedRPM = readRPM();
  }
}
