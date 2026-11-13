// =============================================================================
//  textutil.cpp
// =============================================================================
#include "textutil.h"

#include <windows.h>

namespace lag {

std::wstring widen(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    int need = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                   static_cast<int>(utf8.size()), nullptr, 0);
    if (need <= 0) return std::wstring();
    std::wstring out(static_cast<std::size_t>(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()),
                        &out[0], need);
    return out;
}

std::string narrow(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    int need = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                   static_cast<int>(wide.size()),
                                   nullptr, 0, nullptr, nullptr);
    if (need <= 0) return std::string();
    std::string out(static_cast<std::size_t>(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
                        &out[0], need, nullptr, nullptr);
    return out;
}

std::wstring toWString(long long value) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%lld", value);
    return std::wstring(buf);
}

std::wstring toWString(int value) {
    return toWString(static_cast<long long>(value));
}

}  // namespace lag
