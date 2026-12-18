// SPDX-License-Identifier: MIT
/*
 *
 * This file is part of libdfmt, with ABSOLUTELY NO WARRANTY.
 *
 * MIT License
 *
 * Copyright (c) 2024-2026 Moe-hacker
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 *
 */
#pragma once

#include "dfmt_export.h"

#include <stdio.h>

DFMT_BEGIN_DECLS

// Character art extracted from ruri. Each function writes to Stream using the
// cprintf color markup; colors are omitted automatically when Stream is not a
// terminal and cprintf_print_color_only_tty(true) is active.

// Hoppou ASCII art and the "Is it a moe container?" caption.
DFMT_API void dfmt_print_hoppou_art(FILE *Stream);

// The ruri neofetch-style logo.
DFMT_API void dfmt_print_ruri_logo(FILE *Stream);

// The "RURI" dot-matrix logo from ruri's version output.
DFMT_API void dfmt_print_ruri_version_logo(FILE *Stream);

// The Hakozaki Ruri error cat art.
DFMT_API void dfmt_print_ruri_error_art(FILE *Stream);

DFMT_END_DECLS
