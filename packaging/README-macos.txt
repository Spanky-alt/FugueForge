FugueForge @VERSION@ for macOS 10.15 or later, Apple Silicon and Intel

INSTALL
FugueForge.app        standalone program: move it to Applications
FugueForge.vst3       plug-in for Live, Cubase, Reaper and others:
                      copy to /Library/Audio/Plug-Ins/VST3
FugueForge.component  Audio Unit for Logic, GarageBand and Live:
                      copy to /Library/Audio/Plug-Ins/Components

The files are not notarized by Apple, so macOS blocks them after a download.
To allow them, run in Terminal the lines for what you have installed:
  xattr -dr com.apple.quarantine /Applications/FugueForge.app
  sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/FugueForge.vst3
  sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/Components/FugueForge.component
Then rescan plug-ins in your program. The sound card and the MIDI keyboard of
the standalone program are chosen under Options, top left.
The language is switched with RU / ENG in the top right corner.


УСТАНОВКА
FugueForge.app        отдельная программа: переместите в «Программы»
FugueForge.vst3       плагин для Live, Cubase, Reaper и других:
                      скопируйте в /Library/Audio/Plug-Ins/VST3
FugueForge.component  Audio Unit для Logic, GarageBand и Live:
                      скопируйте в /Library/Audio/Plug-Ins/Components

Файлы не заверены Apple, поэтому после скачивания macOS их блокирует. Чтобы
разрешить запуск, выполните в «Терминале» команды xattr, приведённые выше, для
того, что установили, и обновите список плагинов в своей программе. Звуковая
карта и MIDI-клавиатура отдельной программы выбираются в меню Options слева
вверху. Язык переключается кнопками RU / ENG справа вверху.


LICENCE / ЛИЦЕНЗИЯ
GNU AGPL version 3, without any warranty: see LICENSE.
Source code / исходный код: https://github.com/Spanky-alt/FugueForge
Third-party components: THIRD-PARTY-LICENSES.txt
