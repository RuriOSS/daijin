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
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "cprintf.h"

#include <array>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <poll.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

namespace {

struct ColorBinding {
	const char *Name;
	char *CPRINTF_COLOR__::*Member;
};

constexpr std::array<ColorBinding, 17> ColorBindings = { {
	{ "base", &CPRINTF_COLOR__::base },
	{ "black_fg", &CPRINTF_COLOR__::black_fg },
	{ "red_fg", &CPRINTF_COLOR__::red_fg },
	{ "green_fg", &CPRINTF_COLOR__::green_fg },
	{ "yellow_fg", &CPRINTF_COLOR__::yellow_fg },
	{ "blue_fg", &CPRINTF_COLOR__::blue_fg },
	{ "purple_fg", &CPRINTF_COLOR__::purple_fg },
	{ "cyan_fg", &CPRINTF_COLOR__::cyan_fg },
	{ "white_fg", &CPRINTF_COLOR__::white_fg },
	{ "black_bg", &CPRINTF_COLOR__::black_bg },
	{ "red_bg", &CPRINTF_COLOR__::red_bg },
	{ "green_bg", &CPRINTF_COLOR__::green_bg },
	{ "yellow_bg", &CPRINTF_COLOR__::yellow_bg },
	{ "blue_bg", &CPRINTF_COLOR__::blue_bg },
	{ "purple_bg", &CPRINTF_COLOR__::purple_bg },
	{ "cyan_bg", &CPRINTF_COLOR__::cyan_bg },
	{ "white_bg", &CPRINTF_COLOR__::white_bg },
} };

bool IsRgbColor(std::string_view Color)
{
	if (Color.size() < 2) {
		return false;
	}
	const char Open = Color.front();
	const char Close = Color.back();
	if (!((Open == '{' && Close == '}') || (Open == '[' && Close == ']'))) {
		return false;
	}
	std::string_view Body = Color.substr(1, Color.size() - 2);
	size_t Start = 0;
	for (int Component = 0; Component < 3; ++Component) {
		if (Start >= Body.size() ||
		    !std::isdigit(static_cast<unsigned char>(Body[Start]))) {
			return false;
		}
		unsigned int Value = 0;
		while (Start < Body.size() &&
		       std::isdigit(static_cast<unsigned char>(Body[Start]))) {
			Value = Value * 10u +
				static_cast<unsigned int>(Body[Start] - '0');
			if (Value > 255u) {
				return false;
			}
			++Start;
		}
		if (Component < 2) {
			if (Start >= Body.size() || Body[Start] != ';') {
				return false;
			}
			++Start;
		}
	}
	return Start == Body.size();
}

using ColorAction = std::function<void(std::string &)>;

ColorAction LiteralColorAction(const char *Code)
{
	return [Code](std::string &Out) { Out.append(Code); };
}

ColorAction NamedColorAction(char *CPRINTF_COLOR__::*Member)
{
	return [Member](std::string &Out) {
		Out.append(cprintf_color(-1, nullptr, nullptr).*Member);
	};
}

const std::unordered_map<std::string_view, ColorAction> &FgColorActions()
{
	static const std::unordered_map<std::string_view, ColorAction> Actions = {
		{ "{clear}", LiteralColorAction("\033[0m") },
		{ "{black}", NamedColorAction(&CPRINTF_COLOR__::black_fg) },
		{ "{red}", NamedColorAction(&CPRINTF_COLOR__::red_fg) },
		{ "{green}", NamedColorAction(&CPRINTF_COLOR__::green_fg) },
		{ "{yellow}", NamedColorAction(&CPRINTF_COLOR__::yellow_fg) },
		{ "{blue}", NamedColorAction(&CPRINTF_COLOR__::blue_fg) },
		{ "{purple}", NamedColorAction(&CPRINTF_COLOR__::purple_fg) },
		{ "{cyan}", NamedColorAction(&CPRINTF_COLOR__::cyan_fg) },
		{ "{white}", NamedColorAction(&CPRINTF_COLOR__::white_fg) },
		{ "{base}",
		  [](std::string &Out) {
			  Out.append("\033[38;2;");
			  Out.append(cprintf_color(-1, nullptr, nullptr).base);
			  Out.push_back('m');
		  } },
		{ "{underline}", LiteralColorAction("\033[4m") },
		{ "{highlight}", LiteralColorAction("\033[1m") },
	};
	return Actions;
}

const std::unordered_map<std::string_view, ColorAction> &BgColorActions()
{
	static const std::unordered_map<std::string_view, ColorAction> Actions = {
		{ "[clear]", LiteralColorAction("\033[0m") },
		{ "[black]", NamedColorAction(&CPRINTF_COLOR__::black_bg) },
		{ "[red]", NamedColorAction(&CPRINTF_COLOR__::red_bg) },
		{ "[green]", NamedColorAction(&CPRINTF_COLOR__::green_bg) },
		{ "[yellow]", NamedColorAction(&CPRINTF_COLOR__::yellow_bg) },
		{ "[blue]", NamedColorAction(&CPRINTF_COLOR__::blue_bg) },
		{ "[purple]", NamedColorAction(&CPRINTF_COLOR__::purple_bg) },
		{ "[cyan]", NamedColorAction(&CPRINTF_COLOR__::cyan_bg) },
		{ "[white]", NamedColorAction(&CPRINTF_COLOR__::white_bg) },
		{ "[base]",
		  [](std::string &Out) {
			  Out.append("\033[1;48;2;");
			  Out.append(cprintf_color(-1, nullptr, nullptr).base);
			  Out.push_back('m');
		  } },
		{ "[underline]", LiteralColorAction("\033[4m") },
		{ "[highlight]", LiteralColorAction("\033[1m") },
	};
	return Actions;
}

const char *AddFgColor(const char *Buf, std::string &Out, bool Skip)
{
	const char *Ret = Buf;
	std::array<char, 17> Color {};
	for (int I = 0; I < 16; ++I) {
		if (Buf[I] == '\0') {
			Out.push_back('{');
			return Buf;
		}
		if (Buf[I] == '}') {
			Color[static_cast<size_t>(I)] = Buf[I];
			Color[static_cast<size_t>(I + 1)] = '\0';
			Ret = &Buf[I];
			break;
		}
		Color[static_cast<size_t>(I)] = Buf[I];
		Color[static_cast<size_t>(I + 1)] = '\0';
	}
	const std::string_view ColorView(Color.data());
	const auto &Actions = FgColorActions();
	auto It = Actions.find(ColorView);
	if (It != Actions.end()) {
		if (!Skip) {
			It->second(Out);
		}
		return Ret;
	}
	if (IsRgbColor(ColorView)) {
		if (!Skip) {
			Color[ColorView.size() - 1] = '\0';
			Out.append("\033[38;2;");
			Out.append(Color.data() + 1);
			Out.push_back('m');
		}
		return Ret;
	}
	Out.push_back('{');
	return Buf;
}

const char *AddBgColor(const char *Buf, std::string &Out, bool Skip)
{
	const char *Ret = Buf;
	std::array<char, 17> Color {};
	for (int I = 0; I < 16; ++I) {
		if (Buf[I] == '\0') {
			Out.push_back('[');
			return Buf;
		}
		if (Buf[I] == ']') {
			Color[static_cast<size_t>(I)] = Buf[I];
			Color[static_cast<size_t>(I + 1)] = '\0';
			Ret = &Buf[I];
			break;
		}
		Color[static_cast<size_t>(I)] = Buf[I];
		Color[static_cast<size_t>(I + 1)] = '\0';
	}
	const std::string_view ColorView(Color.data());
	const auto &Actions = BgColorActions();
	auto It = Actions.find(ColorView);
	if (It != Actions.end()) {
		if (!Skip) {
			It->second(Out);
		}
		return Ret;
	}
	if (IsRgbColor(ColorView)) {
		if (!Skip) {
			Color[ColorView.size() - 1] = '\0';
			Out.append("\033[48;2;");
			Out.append(Color.data() + 1);
			Out.push_back('m');
		}
		return Ret;
	}
	Out.push_back('[');
	return Buf;
}

class RawTerminal {
public:
	RawTerminal() {
		if (tcgetattr(STDERR_FILENO, &Old_) != 0) {
			return;
		}
		struct termios New = Old_;
		cfmakeraw(&New);
		if (tcsetattr(STDERR_FILENO, TCSANOW, &New) == 0) {
			Active_ = true;
		}
	}

	~RawTerminal() {
		if (Active_) {
			tcsetattr(STDERR_FILENO, TCSANOW, &Old_);
		}
	}

	RawTerminal(const RawTerminal &) = delete;
	RawTerminal &operator=(const RawTerminal &) = delete;

	explicit operator bool() const { return Active_; }

private:
	struct termios Old_ {};
	bool Active_ = false;
};

std::string GetBgColor()
{
	RawTerminal Terminal;
	if (!Terminal) {
		return {};
	}
	fflush(stderr);
	constexpr std::string_view Query = "\033]11;?\a";
	if (write(STDERR_FILENO, Query.data(), Query.size()) < 0) {
		return {};
	}
	std::array<char, 128> Buffer {};
	size_t Used = 0;
	struct pollfd Pfd {};
	Pfd.fd = STDERR_FILENO;
	Pfd.events = POLLIN;
	int TimeoutMs = 100;
	while (Used + 1 < Buffer.size()) {
		int Ready = poll(&Pfd, 1, TimeoutMs);
		if (Ready < 0) {
			if (errno == EINTR) {
				continue;
			}
			break;
		}
		if (Ready == 0 || !(Pfd.revents & POLLIN)) {
			break;
		}
		ssize_t Count = read(STDERR_FILENO, Buffer.data() + Used,
				     Buffer.size() - 1 - Used);
		if (Count < 0) {
			if (errno == EINTR) {
				continue;
			}
			break;
		}
		if (Count == 0) {
			break;
		}
		Used += static_cast<size_t>(Count);
		Buffer[Used] = '\0';
		const std::string_view ReadView(Buffer.data(), Used);
		if (ReadView.find('\a') != std::string_view::npos ||
		    ReadView.find("\033\\") != std::string_view::npos) {
			break;
		}
		TimeoutMs = 10;
	}
	fflush(stderr);
	if (Used == 0) {
		return {};
	}
	const std::string_view Response(Buffer.data(), Used);
	size_t Prefix = Response.find("rgb:");
	if (Prefix == std::string_view::npos) {
		return {};
	}
	std::string Result;
	for (char Ch : Response.substr(Prefix + 4)) {
		unsigned char Byte = static_cast<unsigned char>(Ch);
		if (Byte == '\a' || Byte == '\033') {
			break;
		}
		if (Byte >= 32 && Byte <= 126) {
			Result.push_back(Ch);
		}
	}
	return Result;
}

bool ParseHexComponent(const std::string &Text, unsigned long &Value)
{
	if (Text.empty()) {
		return false;
	}
	char *End = nullptr;
	errno = 0;
	Value = std::strtoul(Text.c_str(), &End, 16);
	return End != Text.c_str() && *End == '\0' && errno != ERANGE;
}

} // namespace

struct CPRINTF_COLOR__ cprintf_color(int Req, char *Color, char *Value)
{
	static thread_local struct CPRINTF_COLOR__ Colors = {
		const_cast<char *>("254;228;208"), // base
		const_cast<char *>("\033[31m"),    // red_fg
		const_cast<char *>("\033[32m"),    // green_fg
		const_cast<char *>("\033[33m"),    // yellow_fg
		const_cast<char *>("\033[34m"),    // blue_fg
		const_cast<char *>("\033[35m"),    // purple_fg
		const_cast<char *>("\033[36m"),    // cyan_fg
		const_cast<char *>("\033[37m"),    // white_fg
		const_cast<char *>("\033[30m"),    // black_fg
		const_cast<char *>("\033[41m"),    // red_bg
		const_cast<char *>("\033[42m"),    // green_bg
		const_cast<char *>("\033[43m"),    // yellow_bg
		const_cast<char *>("\033[44m"),    // blue_bg
		const_cast<char *>("\033[45m"),    // purple_bg
		const_cast<char *>("\033[46m"),    // cyan_bg
		const_cast<char *>("\033[47m"),    // white_bg
		const_cast<char *>("\033[40m"),    // black_bg
	};
	if (Req >= 0 && Color != nullptr && Value != nullptr) {
		for (const auto &Binding : ColorBindings) {
			if (std::strcmp(Color, Binding.Name) == 0) {
				Colors.*(Binding.Member) = Value;
				break;
			}
		}
	}
	return Colors;
}

bool cprintf_print_color_only_tty(int Req)
{
	static thread_local bool PrintColorOnlyTty = true;
	if (Req != -1) {
		PrintColorOnlyTty = Req != 0;
	}
	return PrintColorOnlyTty;
}

char *cprintf_regen_format(FILE *Stream, const char *Format)
{
	if (Stream == nullptr || Format == nullptr) {
		return nullptr;
	}
	try {
		std::string Out;
		const bool Skip =
		    cprintf_print_color_only_tty(-1) &&
		    !isatty(fileno(Stream));
		const char *P = Format;
		while (*P != '\0') {
			const char *Next = nullptr;
			if (*P == '{') {
				Next = AddFgColor(P, Out, Skip);
			} else if (*P == '[') {
				Next = AddBgColor(P, Out, Skip);
			} else {
				Out.push_back(*P);
				Next = P;
			}
			P = Next + 1;
		}
		if (!Skip) {
			Out.append("\033[0m");
		}
		char *Result = static_cast<char *>(std::malloc(Out.size() + 1));
		if (Result == nullptr) {
			return nullptr;
		}
		std::memcpy(Result, Out.c_str(), Out.size() + 1);
		return Result;
	} catch (...) {
		return nullptr;
	}
}

int cp_xterm_is_dark_mode(void)
{
	try {
		struct stat StatBuf {};
		if (fstat(STDERR_FILENO, &StatBuf) != 0 ||
		    !S_ISCHR(StatBuf.st_mode)) {
			return -1;
		}
		const std::string BgColor = GetBgColor();
		if (BgColor.empty()) {
			return -1;
		}
		size_t Slash1 = BgColor.find('/');
		if (Slash1 == std::string::npos) {
			return -1;
		}
		size_t Slash2 = BgColor.find('/', Slash1 + 1);
		if (Slash2 == std::string::npos) {
			return -1;
		}
		unsigned long R = 0;
		unsigned long G = 0;
		unsigned long B = 0;
		if (!ParseHexComponent(BgColor.substr(0, Slash1), R) ||
		    !ParseHexComponent(
			BgColor.substr(Slash1 + 1, Slash2 - Slash1 - 1), G) ||
		    !ParseHexComponent(BgColor.substr(Slash2 + 1), B)) {
			return -1;
		}
		const double Luminance = (static_cast<double>(R) * 0.299) +
					 (static_cast<double>(G) * 0.587) +
					 (static_cast<double>(B) * 0.114);
		return (Luminance <= 32768.0) ? 1 : 0;
	} catch (...) {
		return -1;
	}
}
