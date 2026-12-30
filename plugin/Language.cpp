#include "Language.h"
#include <mutex>
using namespace juce;
using fugue::Lang;

// The menu and the settings window of the standalone program belong to JUCE, whose own language is English.
static const char* const kStandaloneRu = R"(
"Audio/MIDI Settings..." = "Настройки звука и MIDI..."
"Audio/MIDI Settings" = "Настройки звука и MIDI"
"Save current state..." = "Сохранить состояние..."
"Load a saved state..." = "Загрузить состояние..."
"Reset to default state" = "Сбросить всё к начальному состоянию"
"Save current state" = "Сохранить состояние"
"Load a saved state" = "Загрузить состояние"
"Error whilst saving" = "Ошибка сохранения"
"Couldn't write to the specified file!" = "Не удалось записать файл."
"Error whilst loading" = "Ошибка загрузки"
"Couldn't read from the specified file!" = "Не удалось прочитать файл."
"Active MIDI inputs:" = "MIDI-входы:"
"No MIDI inputs available" = "MIDI-входов нет"
"MIDI Output:" = "MIDI-выход:"
"Active output channels:" = "Каналы выхода:"
"Audio buffer size:" = "Размер буфера:"
"Audio device type:" = "Тип устройства:"
"Sample rate:" = "Частота:"
"Device:" = "Устройство:"
"Output:" = "Выход:"
"Input:" = "Вход:"
"Test" = "Тест"
"Plays a test tone" = "Воспроизвести пробный звук"
"Control Panel" = "Панель драйвера"
"Opens the device's own control panel" = "Открыть панель настроек устройства"
"Reset Device" = "Перезапустить"
"Show advanced settings..." = "Дополнительно..."
"Error when trying to open audio device!" = "Не удалось открыть звуковое устройство!"
"none" = "нет"
)";
static void apply(Lang l) {
    fugue::setLang(l);
    if (JUCEApplicationBase::isStandaloneApp())
        LocalisedStrings::setCurrentMappings(l == Lang::Ru ? new LocalisedStrings(String::fromUTF8(kStandaloneRu), false) : nullptr);
}

File& languageFile() {
   #if JUCE_MAC
    const char* folder = "Application Support/FugueForge";
   #else
    const char* folder = "FugueForge";
   #endif
    static File f = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile(folder).getChildFile("language.txt");
    return f;
}
void loadLanguage() {
    static std::once_flag once;
    std::call_once(once, [] {
        const auto saved = languageFile().existsAsFile() ? languageFile().loadFileAsString().trim() : String();
        if (saved == "ru" || saved == "en") { apply(saved == "ru" ? Lang::Ru : Lang::En); return; }
        const bool russian = SystemStats::getUserLanguage().startsWithIgnoreCase("ru") || SystemStats::getDisplayLanguage().startsWithIgnoreCase("ru");
        apply(russian ? Lang::Ru : Lang::En);
    });
}
bool chooseLanguage(Lang l) {
    apply(l);
    return languageFile().getParentDirectory().createDirectory().wasOk() && languageFile().replaceWithText(l == Lang::En ? "en" : "ru");
}
