// SPDX-License-Identifier: MIT
/*
 *
 * This file is part of cprintf, with ABSOLUTELY NO WARRANTY.
 *
 * MIT License
 *
 * Copyright (c) 2026 Moe-hacker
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

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef _Nullable
#define _Nullable
#endif
#ifndef _Nonnull
#define _Nonnull
#endif

#define CPRINTF_MAJOR DFMT_VERSION_MAJOR
#define CPRINTF_MINOR DFMT_VERSION_MINOR

DFMT_BEGIN_DECLS

// Returns 1 if the terminal background is dark, 0 if light, -1 if unknown.
DFMT_API int cp_xterm_is_dark_mode(void);

// Color support.
struct CPRINTF_COLOR__ {
	char *base;
	char *red_fg;
	char *green_fg;
	char *yellow_fg;
	char *blue_fg;
	char *purple_fg;
	char *cyan_fg;
	char *white_fg;
	char *black_fg;
	char *red_bg;
	char *green_bg;
	char *yellow_bg;
	char *blue_bg;
	char *purple_bg;
	char *cyan_bg;
	char *white_bg;
	char *black_bg;
};
// When req >= 0, updates one named color and returns the current colors.
// When req < 0, returns the current colors unchanged.
DFMT_API struct CPRINTF_COLOR__ cprintf_color(int req, char *color, char *value);
#define cprintf_base_color cprintf_color(-1, NULL, NULL).base

// When req != -1, enables/disables printing colors only on terminals.
// Returns the current setting.
DFMT_API bool cprintf_print_color_only_tty(int req);

// Regenerates a format string with ANSI colors. The returned string is
// heap-allocated and must be freed by the caller. Returns NULL on failure.
DFMT_API char *cprintf_regen_format(FILE *_Nonnull stream,
				    const char *_Nonnull format);

DFMT_END_DECLS

// GNU C statement expressions are used to keep the printf-like return value.
#define cprintf(format, ...)                                                     \
	({                                                                       \
		int cfp_ret__ = 0;                                               \
		char *cfp_buf__ = cprintf_regen_format(stdout, format);          \
		if (!cfp_buf__) {                                                \
			fprintf(stderr, "CPRINTF: Memory allocation failed.\n"); \
			cfp_ret__ = -1;                                          \
		} else {                                                         \
			cfp_ret__ = printf(cfp_buf__, ##__VA_ARGS__);            \
			free(cfp_buf__);                                         \
		}                                                                \
		cfp_ret__;                                                       \
	})
#define cfprintf(stream, format, ...)                                            \
	({                                                                       \
		int cfp_ret__ = 0;                                               \
		char *cfp_buf__ = cprintf_regen_format(stream, format);          \
		if (!cfp_buf__) {                                                \
			fprintf(stderr, "CPRINTF: Memory allocation failed.\n"); \
			cfp_ret__ = -1;                                          \
		} else {                                                         \
			cfp_ret__ = fprintf(stream, cfp_buf__, ##__VA_ARGS__);   \
			free(cfp_buf__);                                         \
		}                                                                \
		cfp_ret__;                                                       \
	})
