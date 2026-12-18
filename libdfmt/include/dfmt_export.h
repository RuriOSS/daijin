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

// libdfmt API version. Keep this in sync with libdfmt's CMake project version.
#define DFMT_VERSION_MAJOR 3
#define DFMT_VERSION_MINOR 1
#define DFMT_VERSION_PATCH 0
#define DFMT_VERSION_STRING "3.1.0"
#define DFMT_VERSION_NUMBER                                                    \
	((DFMT_VERSION_MAJOR * 10000) + (DFMT_VERSION_MINOR * 100) +            \
	 DFMT_VERSION_PATCH)
#define DFMT_VERSION_CHECK(Major, Minor, Patch)                                \
	(((Major) * 10000) + ((Minor) * 100) + (Patch))

// Symbol visibility/import-export marker for all public libdfmt symbols.
#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(DFMT_BUILDING_LIBRARY)
#define DFMT_API __declspec(dllexport)
#else
#define DFMT_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define DFMT_API __attribute__((visibility("default")))
#else
#define DFMT_API
#endif

#ifdef __cplusplus
#define DFMT_BEGIN_DECLS extern "C" {
#define DFMT_END_DECLS }
#else
#define DFMT_BEGIN_DECLS
#define DFMT_END_DECLS
#endif
