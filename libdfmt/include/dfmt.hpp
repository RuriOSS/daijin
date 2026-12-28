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

#include "dfmt.h"

#include <cstdio>
#include <ios>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>

namespace dfmt {

enum class LogLevel {
	Debug,
	Info,
	Warning,
	Error,
};

class DFMT_API LogStream {
public:
	// Streams are written when the temporary LogStream is destroyed.
	// A missing trailing newline is added automatically. Null Stream uses
	// stderr for Warning/Error and stdout for Debug/Info.
	explicit LogStream(LogLevel Level, std::FILE *Stream = nullptr);
	~LogStream();
	LogStream(const LogStream &) = delete;
	LogStream &operator=(const LogStream &) = delete;
	LogStream(LogStream &&Other);
	LogStream &operator=(LogStream &&Other);

	template <typename T>
	LogStream &operator<<(const T &Value)
	{
		Buffer_ << Value;
		return *this;
	}

	LogStream &operator<<(std::ostream &(*Manipulator)(std::ostream &))
	{
		Buffer_ << Manipulator;
		return *this;
	}

	LogStream &operator<<(std::ios_base &(*Manipulator)(std::ios_base &))
	{
		Buffer_ << Manipulator;
		return *this;
	}

private:
	LogLevel Level_;
	std::FILE *Stream_;
	bool Flushed_ = false;
	std::ostringstream Buffer_;
	void Flush();
};

DFMT_API LogStream Log(LogLevel Level, std::FILE *Stream = nullptr);
DFMT_API LogStream Debug(std::FILE *Stream = nullptr);
DFMT_API LogStream Info(std::FILE *Stream = nullptr);
DFMT_API LogStream Warning(std::FILE *Stream = nullptr);
DFMT_API LogStream Error(std::FILE *Stream = nullptr);

} // namespace dfmt
