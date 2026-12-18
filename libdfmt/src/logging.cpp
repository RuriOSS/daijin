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
#include "dfmt.hpp"
#include "cprintf.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace dfmt {
namespace {

constexpr std::string_view LevelColor(LogLevel Level)
{
	switch (Level) {
	case LogLevel::Debug:
		return "{green}";
	case LogLevel::Info:
		return "{base}";
	case LogLevel::Warning:
		return "{yellow}";
	case LogLevel::Error:
		return "{red}";
	}
	return "{base}";
}

std::FILE *ResolveStream(LogLevel Level, std::FILE *Stream)
{
	if (Stream != nullptr) {
		return Stream;
	}
	return (Level == LogLevel::Warning || Level == LogLevel::Error)
		       ? stderr
		       : stdout;
}

} // namespace

LogStream::LogStream(LogLevel Level, std::FILE *Stream)
	: Level_(Level), Stream_(ResolveStream(Level, Stream))
{
}

LogStream::~LogStream()
{
	Flush();
}

LogStream::LogStream(LogStream &&Other)
	: Level_(Other.Level_), Stream_(Other.Stream_),
	  Flushed_(Other.Flushed_), Buffer_(std::move(Other.Buffer_))
{
	Other.Flushed_ = true;
	Other.Stream_ = nullptr;
}

LogStream &LogStream::operator=(LogStream &&Other)
{
	if (this != &Other) {
		Flush();
		Level_ = Other.Level_;
		Stream_ = Other.Stream_;
		Flushed_ = Other.Flushed_;
		Buffer_ = std::move(Other.Buffer_);
		Other.Flushed_ = true;
		Other.Stream_ = nullptr;
	}
	return *this;
}

void LogStream::Flush()
{
	if (Flushed_) {
		return;
	}
	Flushed_ = true;
	if (Stream_ == nullptr) {
		return;
	}
	std::string Message = Buffer_.str();
	if (Message.empty()) {
		return;
	}
	if (Message.back() != '\n') {
		Message.push_back('\n');
	}
	std::string Format = std::string(LevelColor(Level_)) + Message;
	std::unique_ptr<char, decltype(&std::free)> Formatted(
	    cprintf_regen_format(Stream_, Format.c_str()), &std::free);
	if (!Formatted) {
		return;
	}
	std::fputs(Formatted.get(), Stream_);
	std::fflush(Stream_);
}

LogStream Log(LogLevel Level, std::FILE *Stream)
{
	return LogStream(Level, Stream);
}

LogStream Debug(std::FILE *Stream)
{
	return LogStream(LogLevel::Debug, Stream);
}

LogStream Info(std::FILE *Stream)
{
	return LogStream(LogLevel::Info, Stream);
}

LogStream Warning(std::FILE *Stream)
{
	return LogStream(LogLevel::Warning, Stream);
}

LogStream Error(std::FILE *Stream)
{
	return LogStream(LogLevel::Error, Stream);
}

} // namespace dfmt
