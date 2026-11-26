/* The launcher's own text in English and Russian. */
#include "launcher.h"

int lang;

static const WCHAR *const strings[LANGS][T_COUNT] = {
    {
        [T_WINDOW_TITLE] = L"War of the Ring Mod Manager",
        [T_TITLE] = L"WAR OF THE RING",
        [T_SUBTITLE] = L"Mod Manager",
        [T_SECTION_GAME] = L"GAME",
        [T_SECTION_MODS] = L"MODS",
        [T_CHANGE] = L"Change",
        [T_FIND_GAME] = L"Find game\x2026",
        [T_LOOKING] = L"Looking for the game\x2026",
        [T_NOT_FOUND] = L"Game not found",
        [T_NOT_FOUND_HINT] = L"Choose the folder with Rings.exe, or drop Rings.exe or the game's shortcut onto this window.",
        [T_VERSION_KNOWN] = L"Rings.exe %s",
        [T_VERSION_UNKNOWN] = L"Untested Rings.exe: mods may skip some of their changes.",
        [T_PLAY] = L"PLAY",
        [T_STARTING] = L"STARTING\x2026",
        [T_SETTINGS] = L"Settings",
        [T_OPEN_MODS] = L"Open mods folder",
        [T_OPEN_LOG] = L"Open log",
        [T_NO_MODS] = L"No mods installed yet. Put them in the mods folder.",
        [T_DLL_MISSING] = L"%s is missing from the mod's folder.",
        [T_MADE_FOR] = L"Made for Rings.exe %s.",
        [T_CHOOSE_TITLE] = L"Game folder",
        [T_CHOOSE_HINT] = L"Choose where War of the Ring is installed.",
        [T_CHOOSE_NONE] = L"The game was not found on this computer. Browse to its folder.",
        [T_CHOOSE_SEVERAL] = L"That folder holds more than one copy of the game. Choose one.",
        [T_BROWSE] = L"Browse\x2026",
        [T_CANCEL] = L"Cancel",
        [T_DROP_TIP] = L"You can also drop Rings.exe or the game's shortcut onto this window.",
        [T_PICK_TITLE] = L"Choose the War of the Ring folder",
        [T_PICKED_NO_GAME] = L"There is no Rings.exe in that folder or the folders inside it.",
        [T_PICKED_NO_DATA] = L"That Rings.exe has no game data next to it (the Database and Archives folders).",
        [T_SETTINGS_OF] = L"Settings",
        [T_SAVE] = L"Save",
        [T_DEFAULTS] = L"Reset to defaults",
        [T_DESKTOP_RES] = L"Desktop (%d \x00D7 %d)",
        [T_RES_VALUE] = L"%d \x00D7 %d",
        [T_NEED_GAME] = L"Choose the game folder to play.",
        [T_RUNNING] = L"The game is already running.",
        [T_ERR_NO_GAME] = L"Rings.exe is no longer in the game folder.",
        [T_ERR_START] = L"Windows could not start Rings.exe (error %u).",
        [T_ERR_PREPARE] = L"The game could not be prepared for the mods (error %u). Try again.",
        [T_ERR_MOD] = L"%s could not be loaded into the game.",
    },
    {
        [T_WINDOW_TITLE] = L"Война Кольца \x2014 менеджер модов",
        [T_TITLE] = L"ВОЙНА КОЛЬЦА",
        [T_SUBTITLE] = L"Менеджер модов",
        [T_SECTION_GAME] = L"ИГРА",
        [T_SECTION_MODS] = L"МОДЫ",
        [T_CHANGE] = L"Изменить",
        [T_FIND_GAME] = L"Найти игру\x2026",
        [T_LOOKING] = L"Ищем игру\x2026",
        [T_NOT_FOUND] = L"Игра не найдена",
        [T_NOT_FOUND_HINT] = L"Выберите папку с Rings.exe или перетащите в это окно Rings.exe либо ярлык игры.",
        [T_VERSION_KNOWN] = L"Rings.exe %s",
        [T_VERSION_UNKNOWN] = L"Непроверенный Rings.exe: моды могут пропустить часть изменений.",
        [T_PLAY] = L"ИГРАТЬ",
        [T_STARTING] = L"ЗАПУСК\x2026",
        [T_SETTINGS] = L"Настройки",
        [T_OPEN_MODS] = L"Открыть папку модов",
        [T_OPEN_LOG] = L"Открыть журнал",
        [T_NO_MODS] = L"Моды пока не установлены. Положите их в папку модов.",
        [T_DLL_MISSING] = L"В папке мода нет файла %s.",
        [T_MADE_FOR] = L"Сделан для Rings.exe %s.",
        [T_CHOOSE_TITLE] = L"Папка игры",
        [T_CHOOSE_HINT] = L"Выберите, куда установлена «Война Кольца».",
        [T_CHOOSE_NONE] = L"Игра не найдена на этом компьютере. Укажите её папку.",
        [T_CHOOSE_SEVERAL] = L"В этой папке несколько копий игры. Выберите одну.",
        [T_BROWSE] = L"Обзор\x2026",
        [T_CANCEL] = L"Отмена",
        [T_DROP_TIP] = L"Можно также перетащить в это окно Rings.exe или ярлык игры.",
        [T_PICK_TITLE] = L"Выберите папку «Войны Кольца»",
        [T_PICKED_NO_GAME] = L"В этой папке и во вложенных папках нет Rings.exe.",
        [T_PICKED_NO_DATA] = L"Рядом с этим Rings.exe нет данных игры (папок Database и Archives).",
        [T_SETTINGS_OF] = L"Настройки",
        [T_SAVE] = L"Сохранить",
        [T_DEFAULTS] = L"Вернуть по умолчанию",
        [T_DESKTOP_RES] = L"Рабочий стол (%d \x00D7 %d)",
        [T_RES_VALUE] = L"%d \x00D7 %d",
        [T_NEED_GAME] = L"Чтобы играть, выберите папку игры.",
        [T_RUNNING] = L"Игра уже запущена.",
        [T_ERR_NO_GAME] = L"Rings.exe больше нет в папке игры.",
        [T_ERR_START] = L"Windows не смогла запустить Rings.exe (ошибка %u).",
        [T_ERR_PREPARE] = L"Не удалось подготовить игру к модам (ошибка %u). Попробуйте ещё раз.",
        [T_ERR_MOD] = L"Мод «%s» не удалось загрузить в игру.",
    },
};

const WCHAR *T(int id)
{
    const WCHAR *text = strings[lang][id];
    return text ? text : strings[0][id];
}

/* Russian when Windows shows its own text in Russian, English otherwise. */
int text_system_lang(void)
{
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? 1 : 0;
}
