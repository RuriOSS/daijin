// Copyright 2024 RuriOSS
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include "system/ui.hpp"

#include <sys/ioctl.h>
#include <unistd.h>

#include <cstdio>
#include <iostream>

namespace Daijin::Ui {
namespace {

double LastProgress = -1.0;

}  // namespace

void ResetProgress() { LastProgress = -1.0; }

void ShowProgress(double Fraction) {
  if (!isatty(STDOUT_FILENO)) {
    return;
  }
  if (Fraction < 0.0) {
    return;
  }
  if (Fraction > 1.0) {
    Fraction = 1.0;
  }
  if (Fraction - LastProgress < 0.005 && Fraction < 1.0) {
    return;
  }
  LastProgress = Fraction;
  struct winsize Size{};
  unsigned short Width = 40;
  if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &Size) == 0 && Size.ws_col > 20) {
    Width = static_cast<unsigned short>(Size.ws_col - 12);
  }
  unsigned short Filled = static_cast<unsigned short>(Width * Fraction);
  std::cout << "\r\033[?25l\033[32m[";
  std::cout << "\033[38;2;254;228;208m";
  std::cout << std::string(Filled, '/');
  std::cout << "\033[0m";
  std::cout << std::string(Width - Filled, ' ');
  char Percent[32];
  std::snprintf(Percent, sizeof(Percent), "] %.2f%%", Fraction * 100.0);
  std::cout << Percent << "\033[0m" << std::flush;
}

void FinishProgress() {
  if (isatty(STDOUT_FILENO)) {
    ShowProgress(1.0);
    std::cout << "\033[?25h\n" << std::flush;
  }
  ResetProgress();
}

void AbortProgress() {
  if (isatty(STDOUT_FILENO)) {
    std::cout << "\033[?25h\n" << std::flush;
  }
  ResetProgress();
}

}  // namespace Daijin::Ui
