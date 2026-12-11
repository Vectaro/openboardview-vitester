#pragma once

// Tiny translation table for the V-I tester UI. English text is the key; other languages map it.
// Usage: T("Connect"), or TL("Connect", "conn") for an ImGui label with a stable ID.

#include <string>

namespace Tester {

enum Language { kLangEnglish = 0, kLangUkrainian, kLangCount };

void SetLanguage(int lang);
int GetLanguage();
int SystemLanguage();           // best guess from the OS
const char *LanguageName(int lang); // in that language

const char *T(const char *en);
// "Translated text##id": the visible text changes with the language, the ImGui ID does not.
std::string TL(const char *en, const char *id);
// Label for widgets/windows/popups in OpenBoardView code: "Translated###original". The ID stays the
// same in every language, so popups opened under one name are found under the same name.
const char *TRID(const char *en);

} // namespace Tester
