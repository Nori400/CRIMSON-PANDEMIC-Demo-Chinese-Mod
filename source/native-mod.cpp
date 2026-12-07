#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <MinHook.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

namespace {
using Obj = void*;
using Method = const void*;
using Class = void*;
using String = void*;
using Field = void*;
using WideMap = std::unordered_map<std::wstring, std::wstring>;
constexpr std::wstring_view chineseCode = L"zh-Hans";
constexpr std::wstring_view chineseName = L"简体中文";

struct ObjectArray {
    void* klass;
    void* monitor;
    void* bounds;
    size_t length;
    Obj items[1];
};

struct UniTask {
    void* source;
    int16_t token;
};
static_assert(sizeof(UniTask) == 16);

std::filesystem::path modPath;
std::mutex logMutex;
std::unordered_map<std::wstring, WideMap> translations;
HMODULE gameAssembly;

void Log(const char* line) {
    std::lock_guard lock(logMutex);
    std::ofstream log(modPath / L"CrimsonChinese.log", std::ios::app);
    log << line << '\n';
}

std::wstring ReadText(std::ifstream& stream) {
    uint32_t size = 0;
    stream.read(reinterpret_cast<char*>(&size), sizeof(size));
    if (!stream || size > 100000) throw std::runtime_error("Invalid text data length.");
    std::wstring text(size, L'\0');
    stream.read(reinterpret_cast<char*>(text.data()), size * sizeof(wchar_t));
    if (!stream) throw std::runtime_error("Incomplete text data.");
    return text;
}

void ReadTranslations() {
    std::ifstream stream(modPath / L"zh-Hans.bin", std::ios::binary);
    std::array<char, 4> header{};
    uint32_t count = 0;
    stream.read(header.data(), header.size());
    stream.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!stream || header != std::array<char, 4>{'C','P','Z','1'} || count > 100000)
        throw std::runtime_error("Invalid zh-Hans.bin.");
    for (uint32_t index = 0; index < count; ++index) {
        auto table = ReadText(stream);
        auto key = ReadText(stream);
        auto text = ReadText(stream);
        translations[std::move(table)].emplace(std::move(key), std::move(text));
    }
}

#define IL2CPP_API(X) \
    X(domain_get, void*, ()) \
    X(domain_get_assemblies, const void**, (const void*, size_t*)) \
    X(assembly_get_image, const void*, (const void*)) \
    X(image_get_name, const char*, (const void*)) \
    X(class_from_name, Class, (const void*, const char*, const char*)) \
    X(class_get_name, const char*, (Class)) \
    X(class_get_nested_types, Class, (Class, void**)) \
    X(class_get_method_from_name, Method, (Class, const char*, int)) \
    X(class_get_methods, Method, (Class, void**)) \
    X(method_get_name, const char*, (Method)) \
    X(method_get_param_count, uint32_t, (Method)) \
    X(method_get_param, const void*, (Method, uint32_t)) \
    X(type_get_type, int, (const void*)) \
    X(class_get_field_from_name, Field, (Class, const char*)) \
    X(field_get_value, void, (Obj, Field, void*)) \
    X(field_static_get_value, void, (Field, void*)) \
    X(field_static_set_value, void, (Field, void*)) \
    X(object_get_class, Class, (Obj)) \
    X(object_new, Obj, (Class)) \
    X(object_unbox, void*, (Obj)) \
    X(array_new, ObjectArray*, (Class, size_t)) \
    X(gc_wbarrier_set_field, void, (Obj, Obj*, Obj)) \
    X(gchandle_new, uintptr_t, (Obj, bool)) \
    X(gchandle_get_target, Obj, (uintptr_t)) \
    X(runtime_invoke, Obj, (Method, Obj, void**, Obj*)) \
    X(string_new_utf16, String, (const wchar_t*, int32_t)) \
    X(string_chars, const wchar_t*, (String)) \
    X(string_length, int32_t, (String))
#define DECLARE_API(name, result, args) result (*name) args;
struct { IL2CPP_API(DECLARE_API) } api;
#undef DECLARE_API

void LoadApi() {
#define LOAD_API(name, result, args) api.name = reinterpret_cast<decltype(api.name)>(GetProcAddress(gameAssembly, "il2cpp_" #name)); if (!api.name) throw std::runtime_error("Missing il2cpp_" #name);
    IL2CPP_API(LOAD_API)
#undef LOAD_API
}

Class FindClass(const char* assembly, const char* space, const char* name) {
    size_t length = 0;
    auto assemblies = api.domain_get_assemblies(api.domain_get(), &length);
    for (size_t index = 0; index < length; ++index) {
        auto image = api.assembly_get_image(assemblies[index]);
        if (std::string_view(api.image_get_name(image)) == assembly) {
            if (auto klass = api.class_from_name(image, space, name)) return klass;
        }
    }
    throw std::runtime_error(std::string("Class unavailable: ") + name);
}

Method GetMethod(Class klass, const char* name, int count, int firstType = -1) {
    if (firstType == -1) {
        if (auto method = api.class_get_method_from_name(klass, name, count)) return method;
    } else {
        void* cursor = nullptr;
        while (auto method = api.class_get_methods(klass, &cursor)) {
            if (std::string_view(api.method_get_name(method)) == name && api.method_get_param_count(method) == static_cast<uint32_t>(count) &&
                api.type_get_type(api.method_get_param(method, 0)) == firstType) return method;
        }
    }
    throw std::runtime_error(std::string("Method unavailable: ") + name);
}

Field GetField(Class klass, const char* name) {
    if (auto field = api.class_get_field_from_name(klass, name)) return field;
    throw std::runtime_error(std::string("Field unavailable: ") + name);
}

std::wstring_view View(String string) {
    return string ? std::wstring_view(api.string_chars(string), api.string_length(string)) : std::wstring_view();
}

String Text(std::wstring_view text) {
    return api.string_new_utf16(text.data(), static_cast<int32_t>(text.size()));
}

template <class... Args>
Obj Invoke(Method method, Obj instance, Args... args) {
    std::array<void*, sizeof...(args)> parameters{args...};
    Obj exception = nullptr;
    Obj value = api.runtime_invoke(method, instance, parameters.data(), &exception);
    if (exception) throw std::runtime_error(std::string(api.method_get_name(method)) + " threw an IL2CPP exception.");
    return value;
}

template <class T> T Unbox(Obj obj) {
    if (!obj) throw std::runtime_error("Expected a boxed IL2CPP value.");
    return *static_cast<T*>(api.object_unbox(obj));
}

Class stringClass, optionClass;
Field languageCodes, languageDropdown, managerInstance, languageCode;
Method dropdownOptions, captionText, itemText, refreshDropdown, setTextFont, optionCtor;
Method availableLocales, createLocale, setLocaleName, getLocale, addLocale, createFont;
Method createTmpFont, tmpFallbacks, getPreference;
uintptr_t chineseLocaleRoot = 0, chineseFontRoot = 0, tmpFontRoot = 0;
bool initialLanguageApplied = false;

Obj ChineseFont() {
    if (chineseFontRoot) return api.gchandle_get_target(chineseFontRoot);
    const auto bundledFont = modPath / L"NotoSansSC.ttf";
    if (std::filesystem::is_regular_file(bundledFont))
        AddFontResourceExW(bundledFont.c_str(), FR_PRIVATE, nullptr);
    constexpr std::array<std::wstring_view, 5> fontNames{L"Noto Sans SC", L"Microsoft YaHei", L"Malgun Gothic", L"Yu Gothic UI", L"SimSun"};
    auto fonts = api.array_new(stringClass, fontNames.size());
    for (size_t index = 0; index < fontNames.size(); ++index)
        api.gc_wbarrier_set_field(fonts, fonts->items + index, Text(fontNames[index]));
    int size = 24;
    Obj font = Invoke(createFont, nullptr, fonts, &size);
    if (!font) throw std::runtime_error("A Chinese Windows font could not be loaded.");
    chineseFontRoot = api.gchandle_new(font, false);
    return font;
}

void PrepareDropdown(Obj settings) {
    Obj dropdown = nullptr;
    api.field_get_value(settings, languageDropdown, &dropdown);
    if (!dropdown) return;
    ObjectArray* codes = nullptr;
    api.field_static_get_value(languageCodes, &codes);
    if (!codes) return;
    size_t index = 0;
    while (index < codes->length && View(codes->items[index]) != chineseCode) ++index;

    Obj options = Invoke(dropdownOptions, dropdown);
    auto optionsClass = api.object_get_class(options);
    auto count = Unbox<int>(Invoke(GetMethod(optionsClass, "get_Count", 0), options));
    if (count < static_cast<int>(index)) return;
    if (count == static_cast<int>(index)) {
        Obj option = api.object_new(optionClass);
        Invoke(optionCtor, option, Text(chineseName));
        Invoke(GetMethod(optionsClass, "Add", 1), options, option);
        Log("Added Simplified Chinese to the language dropdown.");
    }
    if (index == codes->length) {
        auto expanded = api.array_new(stringClass, codes->length + 1);
        for (size_t current = 0; current < codes->length; ++current)
            api.gc_wbarrier_set_field(expanded, expanded->items + current, codes->items[current]);
        api.gc_wbarrier_set_field(expanded, expanded->items + index, Text(chineseCode));
        api.field_static_set_value(languageCodes, expanded);
    }

    auto font = ChineseFont();
    if (Obj label = Invoke(itemText, dropdown)) Invoke(setTextFont, label, font);
    if (Obj label = Invoke(captionText, dropdown)) Invoke(setTextFont, label, font);
    Invoke(refreshDropdown, dropdown);
}

Obj RegisterChineseLocale() {
    auto provider = Invoke(availableLocales, nullptr);
    if (!provider) throw std::runtime_error("Localization is unavailable.");
    auto providerClass = api.object_get_class(provider);
    getLocale = GetMethod(providerClass, "GetLocale", 1, 0x0e);
    addLocale = GetMethod(providerClass, "AddLocale", 1);
    if (auto locale = Invoke(getLocale, provider, Text(chineseCode))) return locale;
    Obj locale = Invoke(createLocale, nullptr, Text(chineseCode));
    Invoke(setLocaleName, locale, Text(chineseName));
    Invoke(addLocale, provider, locale);
    chineseLocaleRoot = api.gchandle_new(locale, false);
    Log("Registered zh-Hans.");
    return locale;
}

using StartFn = void (*)(Obj, Method);
using SetLanguageFn = void (*)(Obj, String, bool, Method);
using LoadTableFn = UniTask (*)(Obj, String, Obj, int, Method);
using TranslateFn = String (*)(Obj, String, String, Method);
using FontFn = Obj (*)(int, Obj, Method);
StartFn originalStart;
StartFn originalOpen;
SetLanguageFn originalLanguage;
LoadTableFn originalLoadTable;
TranslateFn originalTranslate;
FontFn originalFont;

void Start(Obj settings, Method method) {
    try { PrepareDropdown(settings); } catch (const std::exception& error) { Log(error.what()); }
    originalStart(settings, method);
}

void Open(Obj settings, Method method) {
    originalOpen(settings, method);
    try { PrepareDropdown(settings); } catch (const std::exception& error) { Log(error.what()); }
}

void SetLanguage(Obj manager, String code, bool save, Method method) {
    if (!save && !initialLanguageApplied) {
        initialLanguageApplied = true;
        try {
            String stored = Invoke(getPreference, nullptr, Text(L"Localization.SelectedLocale"), code);
            if (View(stored) == chineseCode) {
                code = stored;
                Log("Restoring saved Simplified Chinese preference.");
            }
        } catch (const std::exception& error) { Log(error.what()); }
    }
    if (View(code) == chineseCode) {
        try { RegisterChineseLocale(); }
        catch (const std::exception& error) { Log(error.what()); return; }
        if (!tmpFontRoot && createTmpFont && tmpFallbacks) {
            try {
                auto font = Invoke(createTmpFont, nullptr, ChineseFont());
                auto fallback = Invoke(tmpFallbacks, nullptr);
                if (font && fallback) {
                    Invoke(GetMethod(api.object_get_class(fallback), "Add", 1), fallback, font);
                    tmpFontRoot = api.gchandle_new(font, false);
                }
            } catch (const std::exception& error) { Log(error.what()); }
        }
    }
    originalLanguage(manager, code, save, method);
}

UniTask LoadTable(Obj manager, String name, Obj locale, int version, Method method) {
    if (locale && chineseLocaleRoot && locale == api.gchandle_get_target(chineseLocaleRoot)) {
        try {
            Obj provider = Invoke(availableLocales, nullptr);
            if (Obj english = Invoke(getLocale, provider, Text(L"en"))) locale = english;
        } catch (const std::exception& error) { Log(error.what()); }
    }
    return originalLoadTable(manager, name, locale, version, method);
}

bool IsChinese(Obj manager) {
    if (!manager) return false;
    String current = nullptr;
    api.field_get_value(manager, languageCode, &current);
    return View(current) == chineseCode;
}

String Translate(Obj manager, String table, String key, Method method) {
    if (IsChinese(manager)) {
        auto category = translations.find(std::wstring(View(table)));
        if (category != translations.end()) {
            auto value = category->second.find(std::wstring(View(key)));
            if (value != category->second.end()) return Text(value->second);
        }
    }
    return originalTranslate(manager, table, key, method);
}

Obj SelectFont(int slot, Obj previous, Method method) {
    Obj manager = nullptr;
    api.field_static_get_value(managerInstance, &manager);
    if (IsChinese(manager)) {
        try { return ChineseFont(); } catch (const std::exception& error) { Log(error.what()); }
    }
    return originalFont(slot, previous, method);
}

template <class Fn>
void AddHook(Method method, Fn replacement, Fn& original) {
    auto address = *static_cast<void* const*>(method);
    auto result = MH_CreateHook(address, reinterpret_cast<void*>(replacement), reinterpret_cast<void**>(&original));
    if (result != MH_OK) throw std::runtime_error(std::string(api.method_get_name(method)) + ": " + MH_StatusToString(result));
}

void InstallLanguageHooks() {
    auto settings = FindClass("Assembly-CSharp.dll", "", "Settings");
    auto manager = FindClass("Assembly-CSharp.dll", "", "LocalizationManager");
    auto localeFont = FindClass("Assembly-CSharp.dll", "CP.Utility", "LocaleFont");
    auto dropdown = FindClass("UnityEngine.UI.dll", "UnityEngine.UI", "Dropdown");
    auto uiText = FindClass("UnityEngine.UI.dll", "UnityEngine.UI", "Text");
    auto locSettings = FindClass("Unity.Localization.dll", "UnityEngine.Localization.Settings", "LocalizationSettings");
    auto locale = FindClass("Unity.Localization.dll", "UnityEngine.Localization", "Locale");
    auto font = FindClass("UnityEngine.TextRenderingModule.dll", "UnityEngine", "Font");
    auto preferences = FindClass("UnityEngine.CoreModule.dll", "UnityEngine", "PlayerPrefs");
    stringClass = FindClass("mscorlib.dll", "System", "String");
    languageCodes = GetField(settings, "_languageCodes");
    languageDropdown = GetField(settings, "_languageDropdown");
    managerInstance = GetField(manager, "<Instance>k__BackingField");
    languageCode = GetField(manager, "<CurrentLanguageCode>k__BackingField");
    dropdownOptions = GetMethod(dropdown, "get_options", 0);
    captionText = GetMethod(dropdown, "get_captionText", 0);
    itemText = GetMethod(dropdown, "get_itemText", 0);
    refreshDropdown = GetMethod(dropdown, "RefreshShownValue", 0);
    setTextFont = GetMethod(uiText, "set_font", 1);
    availableLocales = GetMethod(locSettings, "get_AvailableLocales", 0);
    createLocale = GetMethod(locale, "CreateLocale", 1, 0x0e);
    setLocaleName = GetMethod(locale, "set_LocaleName", 1);
    createFont = GetMethod(font, "CreateDynamicFontFromOSFont", 2, 0x1d);
    getPreference = GetMethod(preferences, "GetString", 2);
    try {
        auto tmp = FindClass("Unity.TextMeshPro.dll", "TMPro", "TMP_FontAsset");
        auto tmpSettings = FindClass("Unity.TextMeshPro.dll", "TMPro", "TMP_Settings");
        createTmpFont = GetMethod(tmp, "CreateFontAsset", 1);
        tmpFallbacks = GetMethod(tmpSettings, "get_fallbackFontAssets", 0);
    } catch (const std::exception& error) { Log(error.what()); }

    void* cursor = nullptr;
    while (auto type = api.class_get_nested_types(dropdown, &cursor)) {
        if (std::string_view(api.class_get_name(type)) == "OptionData") { optionClass = type; break; }
    }
    if (!optionClass) throw std::runtime_error("Dropdown.OptionData is unavailable.");
    optionCtor = GetMethod(optionClass, ".ctor", 1, 0x0e);

    AddHook(GetMethod(settings, "Start", 0), Start, originalStart);
    AddHook(GetMethod(settings, "Open_Settings", 0), Open, originalOpen);
    AddHook(GetMethod(manager, "SetLanguage", 2), SetLanguage, originalLanguage);
    AddHook(GetMethod(manager, "LoadTable", 3), LoadTable, originalLoadTable);
    AddHook(GetMethod(manager, "GetLocalizedString", 2), Translate, originalTranslate);
    AddHook(GetMethod(localeFont, "Get", 2), SelectFont, originalFont);
    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) throw std::runtime_error("Could not enable the language hooks.");
}

using RuntimeInvokeFn = Obj (*)(Method, Obj, void**, Obj*);
RuntimeInvokeFn originalInvoke;
std::atomic<bool> bootstrapComplete = false;

Obj OnRuntimeInvoke(Method method, Obj instance, void** arguments, Obj* exception) {
    if (!bootstrapComplete.load(std::memory_order_relaxed)) {
        size_t assemblies = 0;
        if (auto domain = api.domain_get()) api.domain_get_assemblies(domain, &assemblies);
        if (assemblies > 20 && !bootstrapComplete.exchange(true)) {
            try {
                InstallLanguageHooks();
                Log("Simplified Chinese mod initialized.");
            } catch (const std::exception& error) { Log(error.what()); }
        }
    }
    return originalInvoke(method, instance, arguments, exception);
}
}

DWORD WINAPI InitializeCrimsonChinese(void* module) {
    wchar_t executableName[32768];
    const auto executableLength = GetModuleFileNameW(nullptr, executableName, std::size(executableName));
    if (executableLength == 0 || executableLength >= std::size(executableName) ||
        _wcsicmp(std::filesystem::path(executableName).filename().c_str(), L"CrimsonPandemic.exe") != 0)
        return 0;
    wchar_t moduleName[32768];
    const auto pathLength = GetModuleFileNameW(static_cast<HMODULE>(module), moduleName, std::size(moduleName));
    if (pathLength == 0 || pathLength >= std::size(moduleName)) return 0;
    const std::filesystem::path game = std::filesystem::path(moduleName).parent_path();
    if (!std::filesystem::exists(game / L"CrimsonPandemic.exe")) return 0;
    modPath = game / L"CrimsonChinese";
    if (!std::filesystem::exists(modPath / L"zh-Hans.bin")) return 0;

    try {
        ReadTranslations();
        for (int count = 0; !gameAssembly && count < 20000; ++count) {
            gameAssembly = GetModuleHandleW(L"GameAssembly.dll");
            if (!gameAssembly) Sleep(1);
        }
        if (!gameAssembly) throw std::runtime_error("The game engine did not start.");
        const auto base = reinterpret_cast<const std::byte*>(gameAssembly);
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (pe->FileHeader.TimeDateStamp != 0x6ae955b3 || pe->OptionalHeader.SizeOfImage != 84713472)
            throw std::runtime_error("This Demo build is not supported by the installed language mod.");
        LoadApi();
        auto entry = reinterpret_cast<void*>(api.runtime_invoke);
        if (MH_Initialize() != MH_OK ||
            MH_CreateHook(entry, reinterpret_cast<void*>(OnRuntimeInvoke), reinterpret_cast<void**>(&originalInvoke)) != MH_OK ||
            MH_EnableHook(entry) != MH_OK)
            throw std::runtime_error("Could not register the language initialization hook.");
    } catch (const std::exception& error) {
        Log(error.what());
    }
    return 0;
}
