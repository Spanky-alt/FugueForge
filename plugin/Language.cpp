#include "Language.h"
#include <mutex>
using namespace juce;
using fugue::Lang;

File& languageFile() {
    static File f = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("FugueForge").getChildFile("language.txt");
    return f;
}
void loadLanguage() {
    static std::once_flag once;
    std::call_once(once, [] {
        const auto saved = languageFile().existsAsFile() ? languageFile().loadFileAsString().trim() : String();
        if (saved == "ru" || saved == "en") { fugue::setLang(saved == "ru" ? Lang::Ru : Lang::En); return; }
        const bool russian = SystemStats::getUserLanguage().startsWithIgnoreCase("ru") || SystemStats::getDisplayLanguage().startsWithIgnoreCase("ru");
        fugue::setLang(russian ? Lang::Ru : Lang::En);
    });
}
bool chooseLanguage(Lang l) {
    fugue::setLang(l);
    return languageFile().getParentDirectory().createDirectory().wasOk() && languageFile().replaceWithText(l == Lang::En ? "en" : "ru");
}
