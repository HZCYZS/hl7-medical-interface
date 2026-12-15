#pragma once
#include <string>
#include <vector>

#ifdef _WIN32
//windows 的代码：
#include <windows.h>

// 将 UTF-8 编码转换为 GBK 编码
static std::string convertUTF8toGBK(const std::string& utf8String)
{
	int bufferSize = MultiByteToWideChar(CP_UTF8, 0, utf8String.c_str(), -1, NULL, 0);
	if (bufferSize == 0) {
		return "";
	}

	std::vector<wchar_t> wideBuffer(bufferSize);
	MultiByteToWideChar(CP_UTF8, 0, utf8String.c_str(), -1, wideBuffer.data(), bufferSize);

	bufferSize = WideCharToMultiByte(CP_ACP, 0, wideBuffer.data(), -1, NULL, 0, NULL, NULL);
	if (bufferSize == 0) {
		return "";
	}

	std::vector<char> gbkBuffer(bufferSize);
	WideCharToMultiByte(CP_ACP, 0, wideBuffer.data(), -1, gbkBuffer.data(), bufferSize, NULL, NULL);

	std::string gbkString(gbkBuffer.data());

	return gbkString;
}

// 将 GBK 编码转换为 UTF-8 编码
static std::string convertGBKtoUTF8(const std::string& gbkString)
{
	int bufferSize = MultiByteToWideChar(CP_ACP, 0, gbkString.c_str(), -1, NULL, 0);
	if (bufferSize == 0) {
		return "";
	}

	std::vector<wchar_t> wideBuffer(bufferSize);
	MultiByteToWideChar(CP_ACP, 0, gbkString.c_str(), -1, wideBuffer.data(), bufferSize);

	bufferSize = WideCharToMultiByte(CP_UTF8, 0, wideBuffer.data(), -1, NULL, 0, NULL, NULL);
	if (bufferSize == 0) {
		return "";
	}

	std::vector<char> utf8Buffer(bufferSize);
	WideCharToMultiByte(CP_UTF8, 0, wideBuffer.data(), -1, utf8Buffer.data(), bufferSize, NULL, NULL);

	std::string utf8String(utf8Buffer.data());

	return utf8String;
}

#else
//Linux的代码：
#include <iconv.h>

// 将 GBK 编码转换为 UTF-8 编码
static std::string convertGBKtoUTF8(const std::string& gbkString) {
	iconv_t cd;
	const char* gbkPtr = gbkString.c_str();
	size_t gbkLen = gbkString.length();

	std::vector<char> utf8Buffer(gbkLen * 3 + 1);  // 预留一个字节放置终止符'\0'
	char* utf8Ptr = utf8Buffer.data();
	size_t utf8Size = utf8Buffer.size();

	cd = iconv_open("UTF-8", "GBK");  // 打开转换描述符
	if (cd == (iconv_t)-1) {
		perror("iconv_open");
		return "";
	}

	if (iconv(cd, const_cast<char**>(&gbkPtr), &gbkLen, &utf8Ptr, &utf8Size) == (size_t)-1) {
		perror("iconv");
		iconv_close(cd);
		return "";
	}

	iconv_close(cd);
	*utf8Ptr = '\0';  // 添加终止符

	std::string utf8String(utf8Buffer.data());

	return utf8String;
}

// 将 UTF-8 编码转换为 GBK 编码
static std::string convertUTF8toGBK(const std::string& utf8String) {
	iconv_t cd;
	const char* utf8Ptr = utf8String.c_str();
	size_t utf8Len = utf8String.length();

	std::vector<char> gbkBuffer(utf8Len * 2 + 1);  // 预留一个字节放置终止符'\0'
	char* gbkPtr = gbkBuffer.data();
	size_t gbkSize = gbkBuffer.size();

	cd = iconv_open("GBK", "UTF-8");  // 打开转换描述符
	if (cd == (iconv_t)-1) {
		perror("iconv_open");
		return "";
	}

	if (iconv(cd, const_cast<char**>(&utf8Ptr), &utf8Len, &gbkPtr, &gbkSize) == (size_t)-1) {
		perror("iconv");
		iconv_close(cd);
		return "";
	}

	iconv_close(cd);
	*gbkPtr = '\0';  // 添加终止符

	std::string gbkString(gbkBuffer.data());

	return gbkString;
}

#endif // 
