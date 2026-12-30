#pragma once
#include <string>

// Interface language. The program composes and stores all its messages in Russian; they are translated when shown.
// That way fugues that already exist, and those in saved files, change language without being generated again.
namespace fugue {
enum class Lang { Ru, En };
Lang lang();
void setLang(Lang);
std::string toEnglish(const std::string& russian);      // unknown text comes back unchanged
inline std::string localize(const std::string& russian) { return lang() == Lang::En ? toEnglish(russian) : russian; }
}
