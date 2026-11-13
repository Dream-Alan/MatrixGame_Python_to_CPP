// =============================================================================
//  textutil.h —— UTF-8 / UTF-16 字符串互转
// -----------------------------------------------------------------------------
//  Win32 的 Unicode 接口一律使用 UTF-16（wchar_t），而 std::string / 文件读写
//  使用 UTF-8。程序里所有中文界面文字都以 L"..." 宽字面量书写，
//  只有存档 JSON 等文本文件才转成 UTF-8。
// =============================================================================
#ifndef LAG_TEXTUTIL_H
#define LAG_TEXTUTIL_H

#include <string>

namespace lag {

// UTF-8 -> UTF-16
std::wstring widen(const std::string& utf8);

// UTF-16 -> UTF-8
std::string narrow(const std::wstring& wide);

// 数字 -> 文本（避免到处写 std::to_wstring）
std::wstring toWString(long long value);
std::wstring toWString(int value);

}  // namespace lag

#endif  // LAG_TEXTUTIL_H
