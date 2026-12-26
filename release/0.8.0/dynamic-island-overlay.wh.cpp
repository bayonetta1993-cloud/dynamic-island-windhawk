// ==WindhawkMod==
// @id              dynamic-island-overlay
// @name            Dynamic Island Overlay
// @description     Non-activating desktop overlay with media, audio and system widgets
// @version         0.8.0
// @author          Workspace
// @include         explorer.exe
// @compilerOptions -DNOMINMAX -DWIN32_LEAN_AND_MEAN -ldxgi -lwinhttp -liphlpapi -ld2d1 -lgdiplus -lshcore -lgdi32 -luser32 -lole32 -loleaut32 -luuid -lshell32 -lpdh -lruntimeobject -lwindowsapp
// ==/WindhawkMod==

// ==WindhawkModSettings==
/*
- monitor: primary
  $name: Monitor
  $options:
  - primary: Primary monitor
  - cursor: Monitor under the pointer when settings are applied
- offsetX: 0
  $name: Horizontal offset (DIP)
- offsetY: 8
  $name: Distance from the top of the work area (DIP)
- hoverMs: 80
  $name: Hover delay (ms)
- animationMs: 280
  $name: Expansion duration (ms)
- keyboard: true
  $name: Enable Ctrl+Alt+Left/Right while expanded
- showMusic: true
  $name: Kompakte Island während der Wiedergabe anzeigen
- autoExpand: true
  $name: Expand for notifications and downloads
- triggerWidth: 460
  $name: Breite der unsichtbaren Randzone (DIP)
- triggerHeight: 24
  $name: Höhe der Randzone (DIP)
- tolerance: 24
  $name: Maus-Toleranz (DIP)
- hideDelay: 450
  $name: Wartezeit vor dem Schließen (ms)
- weatherLocation: berlin
  $name: Wetter und Ortszeit
  $options:
  - berlin: Berlin
  - hamburg: Hamburg
  - muenchen: München
  - koeln: Köln
  - frankfurt: Frankfurt am Main
  - wien: Wien
  - disabled: Wetter aus (Windows-Ortszeit)
- weatherMotion: true
  $name: Wettereffekte animieren
- notificationAccess: disabled
  $name: Benachrichtigungszugriff
  $description: Bei der ersten Aktivierung erscheint eine geführte Einrichtung. Zum Wiederholen Aus speichern und erneut aktivieren.
  $options:
  - disabled: Aus
  - enabled: Aktivieren und Windows-Freigabe anfragen
  - manage: Windows-Datenschutz öffnen
  - remove: Bridge und Zertifikat entfernen …
- backdropBlur: true
  $name: Hintergrund weichzeichnen (abhängig von Windows)
- startNotificationBridge: true
  $name: Installierte Island Bridge für Hinweise beim Laden starten
- dwellMs: 4000
  $name: Event display time (ms)
- notificationApps: ""
  $name: Notification app filter (semicolon-separated app names or AUMIDs)
- notificationBridgePfn: ""
  $name: Notification bridge package family name
- downloadFolder: ""
  $name: Browser download folder (blank uses Windows Downloads)
*/
// ==/WindhawkModSettings==

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <winhttp.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <d2d1.h>
#include <dxgi.h>
#include <winrt/Windows.Data.Json.h>
#include <ctime>
#include <objidl.h>
#include <roapi.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shellscalingapi.h>
#include <pdhmsg.h>
#include <chrono>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <atomic>
#include <bits.h>
#include <pdh.h>
#include <ole2.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace fs = std::filesystem;
using namespace Gdiplus;
using namespace winrt::Windows::Media::Control;
using winrt::com_ptr;
using Bytes = std::vector<uint8_t>;

constexpr wchar_t kClass[] = L"Windhawk.DynamicIslandOverlay.Overlay";
constexpr UINT kData = WM_APP + 1;
constexpr UINT kSettings = WM_APP + 2;
enum Panel { Home, Media, Volume, Performance, Downloads, Notifications, ClipboardPanel, PanelCount };
enum class Action { Dismiss, Previous, Toggle, Next, VolumeLevel };
constexpr std::array<const wchar_t*, PanelCount> kLabels{
    L"Start", L"Musik", L"Audio", L"System", L"Downloads", L"Hinweise", L"Zwischenablage"};

struct Settings {
    bool cursorMonitor{}, keyboard{}, autoExpand{}, showMusic{};
    int x{}, y{}, hover{}, duration{}, triggerWidth{}, triggerHeight{}, tolerance{}, hideDelay{}, dwell{};
    std::wstring location;
    bool weatherMotion{}, startNotificationBridge{}, backdropBlur{};
    std::wstring notificationAccess;
    std::wstring notificationApps;
    fs::path bridge, downloads;
};

std::wstring Setting(PCWSTR key) {
    PCWSTR value = Wh_GetStringSetting(key);
    std::wstring result = value ? value : L"";
    if (value) Wh_FreeStringSetting(value);
    return result;
}

fs::path KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR path = nullptr;
    fs::path result;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) result = path;
    CoTaskMemFree(path);
    return result;
}

std::wstring Location(const std::wstring& key) {
    if (key == L"disabled") return {};
    if (key == L"hamburg") return L"Hamburg,53.5511,9.9937";
    if (key == L"muenchen") return L"München,48.1351,11.5820";
    if (key == L"koeln") return L"Köln,50.9375,6.9603";
    if (key == L"frankfurt") return L"Frankfurt am Main,50.1109,8.6821";
    if (key == L"wien") return L"Wien,48.2082,16.3738";
    // Preserve manually entered coordinates from version 0.3.
    if (std::count(key.begin(), key.end(), L',') == 2) return key;
    return L"Berlin,52.52,13.405";
}

Settings LoadSettings() {
    Settings s;
    s.cursorMonitor = Setting(L"monitor") == L"cursor";
    s.x = std::clamp(Wh_GetIntSetting(L"offsetX"), -8000, 8000);
    s.y = std::clamp(Wh_GetIntSetting(L"offsetY"), 0, 8000);
    s.hover = std::clamp(Wh_GetIntSetting(L"hoverMs"), 0, 1000);
    s.duration = std::clamp(Wh_GetIntSetting(L"animationMs"), 0, 700);
    s.keyboard = Wh_GetIntSetting(L"keyboard") != 0;
    s.triggerWidth = std::clamp(Wh_GetIntSetting(L"triggerWidth"), 80, 2000);
    s.triggerHeight = std::clamp(Wh_GetIntSetting(L"triggerHeight"), 2, 100);
    s.tolerance = std::clamp(Wh_GetIntSetting(L"tolerance"), 0, 100);
    s.hideDelay = std::clamp(Wh_GetIntSetting(L"hideDelay"), 0, 3000);
    s.location = Location(Setting(L"weatherLocation"));
    s.notificationAccess = Setting(L"notificationAccess");
    s.backdropBlur = Wh_GetIntSetting(L"backdropBlur") != 0;
    s.weatherMotion = Wh_GetIntSetting(L"weatherMotion") != 0;
    s.startNotificationBridge = Wh_GetIntSetting(L"startNotificationBridge") != 0;
    s.dwell = std::clamp(Wh_GetIntSetting(L"dwellMs"), 1000, 10000);
    s.showMusic = Wh_GetIntSetting(L"showMusic") != 0;
    s.autoExpand = Wh_GetIntSetting(L"autoExpand") != 0;
    s.notificationApps = Setting(L"notificationApps");
    auto pfn = Setting(L"notificationBridgePfn");
    auto local = KnownFolder(FOLDERID_LocalAppData);
    if (!local.empty() && !pfn.empty() &&
        pfn.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") ==
            std::wstring::npos && pfn.find(L'_') != std::wstring::npos) {
        s.bridge = local / L"Packages" / pfn / L"LocalState";
    }
    s.downloads = Setting(L"downloadFolder");
    if (s.downloads.empty()) s.downloads = KnownFolder(FOLDERID_Downloads);
    if (s.downloads.is_relative() ||
        s.downloads.native().rfind(L"\\\\", 0) == 0) s.downloads.clear();
    return s;
}

struct MixerRow {
    std::wstring key, name;
    float level{};
    BOOL muted{};
    bool mic{}, master{};
    bool operator==(const MixerRow&) const = default;
};

struct Card {
    std::wstring cpuInfo, ramInfo;
    std::vector<MixerRow> channels;
    std::wstring title, detail, note, key;
    std::shared_ptr<const Bytes> image;
    double level{-1};
    int hour{}, weatherCode{-1}, gpuTemp{-1};
    bool daylight{};
    double vramUsed{-1}, vramTotal{-1};
    bool active{}, playing{};
    std::array<double, 3> usage{-1, -1, -1};
    std::array<float, 40> history{};
    std::wstring appId;

    bool operator==(const Card&) const = default;
    Card() = default;
    Card(std::wstring title, std::wstring detail = {}, std::wstring note = {})
        : title(std::move(title)), detail(std::move(detail)), note(std::move(note)) {}
};

using Snapshot = std::array<Card, PanelCount>;

std::wstring Lower(std::wstring value) {
    for (auto& ch : value) ch = static_cast<wchar_t>(std::towlower(ch));
    return value;
}

std::wstring Utf8(const std::string& value) {
    if (value.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                   static_cast<int>(value.size()), nullptr, 0);
    if (!size) return {};
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                        static_cast<int>(value.size()), result.data(), size);
    return result;
}

std::shared_ptr<const Bytes> ReadImage(const fs::path& path) {
    std::error_code ec;
    auto length = fs::file_size(path, ec);
    if (ec || !length || length > 2 * 1024 * 1024) return {};
    auto bytes = std::make_shared<Bytes>(static_cast<size_t>(length));
    std::ifstream file(path, std::ios::binary);
    if (!file.read(reinterpret_cast<char*>(bytes->data()), bytes->size())) return {};
    return bytes;
}

// Notifications ---------------------------------------------------------------

// Activate only the installed package through its registered AppUserModelID.
bool StartBridge(const Settings& settings, bool requestAccess) {
    std::wstring appId;
    if (!settings.bridge.empty()) {
        auto family = settings.bridge.parent_path().filename().native();
        if (family.starts_with(L"IslandNotificationBridge_")) appId = family + L"!App";
    }
    if (appId.empty()) {
        // A registered package may not have written its first snapshot yet.
        com_ptr<IShellItem> folder;
        com_ptr<IEnumShellItems> items;
        if (SUCCEEDED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr,
                                         IID_PPV_ARGS(folder.put()))) &&
            SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(items.put())))) {
            com_ptr<IShellItem> item;
            while (items->Next(1, item.put(), nullptr) == S_OK) {
                PWSTR id{};
                if (SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &id)) && id) {
                    std::wstring candidate(id);
                    CoTaskMemFree(id);
                    if (candidate.starts_with(L"IslandNotificationBridge_") && candidate.ends_with(L"!App")) {
                        appId = candidate;
                        break;
                    }
                }
                item = nullptr;
            }
        }
    }
    com_ptr<IApplicationActivationManager> manager;
    if (appId.empty() || FAILED(CoCreateInstance(__uuidof(ApplicationActivationManager), nullptr,
        CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(manager.put())))) {
        Wh_Log(L"Island Bridge unavailable. Deploy the included notification-bridge project.");
        return false;
    }
    DWORD pid{};
    HRESULT hr = manager->ActivateApplication(appId.c_str(), requestAccess ? L"access" : L"",
                                               AO_NOERRORUI, &pid);
    if (FAILED(hr)) Wh_Log(L"Bridge activation failed (0x%08X)", static_cast<unsigned>(hr));
    return SUCCEEDED(hr);
}

class NotificationModule {
    std::wstring iconKey_;
    std::shared_ptr<const Bytes> icon_;

    static bool Allowed(const Settings& settings, const std::wstring& name,
                        const std::wstring& appId) {
        if (settings.notificationApps.empty()) return true;
        std::wistringstream list(settings.notificationApps);
        std::wstring entry;
        while (std::getline(list, entry, L';')) {
            auto begin = entry.find_first_not_of(L" \t");
            if (begin == std::wstring::npos) continue;
            auto last = entry.find_last_not_of(L" \t");
            entry = Lower(entry.substr(begin, last - begin + 1));
            if (entry == Lower(name) || entry == Lower(appId)) return true;
        }
        return false;
    }

public:
    fs::path discovered_;
    ULONGLONG scanAt_{};

    Card Read(Settings& settings) {
        if (settings.bridge.empty()) {
            if (GetTickCount64() >= scanAt_) {
                scanAt_ = GetTickCount64() + 15000;
                std::error_code ec;
                auto root = KnownFolder(FOLDERID_LocalAppData) / L"Packages";
                fs::file_time_type newest = fs::file_time_type::min();
                discovered_.clear();
                for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
                    if (!it->path().filename().native().starts_with(L"IslandNotificationBridge_")) continue;
                    auto dir = it->path() / L"LocalState";
                    std::error_code error;
                    if (!fs::exists(dir / L"island-bridge-v1", error)) continue;
                    auto stamp = fs::last_write_time(dir / L"notifications.tsv", error);
                    if (!error && stamp > newest) {
                        newest = stamp;
                        discovered_ = dir;
                    }
                }
            }
            settings.bridge = discovered_;
        }
        if (settings.bridge.empty()) return {};
        auto index = settings.bridge / L"notifications.tsv";
        std::error_code ec;
        auto stamp = fs::last_write_time(index, ec);
        if (ec || fs::file_time_type::clock::now() - stamp > std::chrono::seconds(15))
            return {};
        std::ifstream input(index, std::ios::binary);
        std::string line;
        if (!std::getline(input, line) || line != "island-v1")
            return {};
        for (int i = 0; i < 30 && std::getline(input, line); ++i) {
            if (line.size() > 8192) continue;
            std::array<std::string, 5> fields;
            std::istringstream parser(line);
            for (auto& field : fields) std::getline(parser, field, '\t');
            if (fields[0].empty() ||
                fields[0].find_first_not_of("0123456789") != std::string::npos) continue;
            auto app = Utf8(fields[1]);
            auto appId = Utf8(fields[2]);
            if (!Allowed(settings, app, appId)) continue;
            Card card{Utf8(fields[3]), Utf8(fields[4]), app};
            if (card.title.empty()) card.title = app;
            card.key = Utf8(fields[0]);
            card.appId = appId;
            const auto iconPath = settings.bridge / (fields[0] + ".icon");
            if (iconKey_ != iconPath.native() || !icon_) {
                iconKey_ = iconPath.native();
                icon_ = ReadImage(iconPath);
            }
            card.image = icon_;
            card.active = true;
            return card;
        }
        return {};
    }

    void Dismiss(const Settings& settings, const std::wstring& key) {
        const auto& folder = settings.bridge.empty() ? discovered_ : settings.bridge;
        if (folder.empty() || key.empty() ||
            key.find_first_not_of(L"0123456789") != std::wstring::npos) return;
        std::ofstream(folder / (key + L".dismiss"), std::ios::binary);
    }

    static void Open(const std::wstring& appId) {
        if (appId.empty() || appId.size() > 255 ||
            appId.find_first_of(L"\\/:\r\n\t") != std::wstring::npos) return;
        auto address = L"shell:AppsFolder\\" + appId;
        auto result = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        if (result <= 32) Wh_Log(L"Unable to open app in AppsFolder (%lld)", static_cast<long long>(result));
    }
};

// Media via the global System Media Transport Controls session manager ---------

class MediaModule {
    GlobalSystemMediaTransportControlsSessionManager manager_{nullptr};
    GlobalSystemMediaTransportControlsSession session_{nullptr};
    std::wstring key_;
    std::shared_ptr<const Bytes> art_;
    ULONGLONG retryAt_{}, nextArtAt_{};

public:
    Card Read() {
        try {
            const auto now = GetTickCount64();
            if (!manager_ && now >= retryAt_) {
                retryAt_ = now + 10000;
                manager_ = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            }
            if (!manager_) return {};
            session_ = manager_.GetCurrentSession();
            if (!session_) {
                key_.clear();
                art_.reset();
                return {};
            }
            auto properties = session_.TryGetMediaPropertiesAsync().get();
            Card card{properties.Title().c_str(), properties.Artist().c_str(),
                      session_.SourceAppUserModelId().c_str()};
            if (card.title.empty()) card.title = L"Medien";
            if (auto info = session_.GetPlaybackInfo()) {
                card.playing = info.PlaybackStatus() ==
                    GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
            }
            try {
                auto timeline = session_.GetTimelineProperties();
                if (timeline && timeline.EndTime() > timeline.StartTime()) {
                    auto duration = timeline.EndTime() - timeline.StartTime();
                    auto position = timeline.Position() - timeline.StartTime();
                    card.level = std::clamp(double(position.count()) / duration.count(), 0., 1.);
                }
            } catch (const winrt::hresult_error&) {
                // Some live streams have no seekable timeline.
            }
            card.key = card.note + L"\n" + card.title + L"\n" + card.detail;
            if (key_ != card.key) {
                key_ = card.key;
                art_.reset();
                nextArtAt_ = 0;
            }
            if (!art_ && now >= nextArtAt_) {
                nextArtAt_ = now + 10000;
                if (auto thumbnail = properties.Thumbnail()) {
                    try {
                        auto stream = thumbnail.OpenReadAsync().get();
                        const auto size = stream.Size();
                        if (size && size <= 2 * 1024 * 1024) {
                            winrt::Windows::Storage::Streams::DataReader reader{stream};
                            if (reader.LoadAsync(static_cast<uint32_t>(size)).get() == size) {
                                auto bytes = std::make_shared<Bytes>(static_cast<size_t>(size));
                                reader.ReadBytes(winrt::array_view<uint8_t>{*bytes});
                                art_ = std::move(bytes);
                            }
                        }
                    } catch (const winrt::hresult_error&) {
                        // Artwork can disappear while switching tracks.
                    }
                }
            }
            card.image = art_;
            card.active = true;
            return card;
        } catch (const winrt::hresult_error&) {
            manager_ = nullptr;
            session_ = nullptr;
            retryAt_ = GetTickCount64() + 10000;
            return {};
        }
    }

    void Control(Action action, const std::wstring& expectedKey) {
        if (!session_ || expectedKey != key_) return;
        try {
            bool accepted = false;
            if (action == Action::Previous) accepted = session_.TrySkipPreviousAsync().get();
            if (action == Action::Next) accepted = session_.TrySkipNextAsync().get();
            if (action == Action::Toggle) accepted = session_.TryTogglePlayPauseAsync().get();
            if (!accepted) Wh_Log(L"SMTC session declined the requested control");
        } catch (const winrt::hresult_error& error) {
            Wh_Log(L"SMTC control failed (0x%08X)", static_cast<unsigned>(error.code().value));
        }
    }
};

// Core Audio objects stay in the worker apartment. UI commands identify
// sessions by their instance ID, even when the device list changes mid-drag.
class VolumeModule {
    com_ptr<IMMDeviceEnumerator> enumerator_;
    std::map<std::wstring, com_ptr<ISimpleAudioVolume>> sessions_;
    std::map<std::wstring, com_ptr<IAudioEndpointVolume>> masters_;

    static std::wstring AppName(DWORD pid) {
        if (!pid) return L"Systemklänge";
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (process) {
            wchar_t path[1024]{};
            DWORD length = ARRAYSIZE(path);
            BOOL success = QueryFullProcessImageNameW(process, 0, path, &length);
            CloseHandle(process);
            if (success) return fs::path(path).stem().native();
        }
        return L"App " + std::to_wstring(pid);
    }

    void Master(Card& card, EDataFlow flow) {
        com_ptr<IMMDevice> device;
        com_ptr<IAudioEndpointVolume> master;
        bool mic = flow == eCapture;
        if (FAILED(enumerator_->GetDefaultAudioEndpoint(flow, eMultimedia, device.put())) ||
            FAILED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER,
                                    nullptr, master.put_void()))) return;
        LPWSTR deviceId{};
        if (FAILED(device->GetId(&deviceId)) || !deviceId) return;
        MixerRow row;
        row.key = std::wstring(mic ? L"in:" : L"out:") + deviceId;
        CoTaskMemFree(deviceId);
        row.name = mic ? L"Mikrofon" : L"Gesamt";
        row.mic = mic;
        row.master = true;
        if (FAILED(master->GetMasterVolumeLevelScalar(&row.level))) return;
        master->GetMute(&row.muted);
        masters_[row.key] = master;
        card.channels.push_back(row);
        if (!mic) {
            card.level = row.level;
            card.detail = std::to_wstring(std::lround(100 * row.level)) + L" %";
            if (row.muted) card.detail += L" · stumm";
        }
    }

    void Sessions(Card& card, IMMDevice* device, bool mic) {
        com_ptr<IAudioSessionManager2> manager;
        com_ptr<IAudioSessionEnumerator> list;
        int count{};
        if (FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER,
                                    nullptr, manager.put_void())) ||
            FAILED(manager->GetSessionEnumerator(list.put())) || FAILED(list->GetCount(&count))) return;
        for (int i = 0; i < count; ++i) {
            com_ptr<IAudioSessionControl> control;
            AudioSessionState state{};
            if (FAILED(list->GetSession(i, control.put())) ||
                FAILED(control->GetState(&state)) || state != AudioSessionStateActive) continue;
            auto info = control.try_as<IAudioSessionControl2>();
            auto slider = control.try_as<ISimpleAudioVolume>();
            if (!info || !slider) continue;
            LPWSTR instance{};
            DWORD pid{};
            MixerRow row;
            if (FAILED(info->GetProcessId(&pid)) || FAILED(slider->GetMasterVolume(&row.level)) ||
                FAILED(info->GetSessionInstanceIdentifier(&instance)) || !instance) continue;
            row.key = std::wstring(mic ? L"capture:" : L"render:") + instance;
            CoTaskMemFree(instance);
            row.mic = mic;
            row.name = AppName(pid);
            slider->GetMute(&row.muted);
            sessions_[row.key] = slider;
            card.channels.push_back(std::move(row));
        }
    }

public:
    Card Read(bool expanded) {
        Card card;
        masters_.clear();
        sessions_.clear();
        if (!enumerator_ && FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
            CLSCTX_INPROC_SERVER, IID_PPV_ARGS(enumerator_.put())))) return card;
        Master(card, eRender);
        Master(card, eCapture);
        if (expanded) {
            for (auto flow : {eRender, eCapture}) {
                com_ptr<IMMDeviceCollection> devices;
                UINT count{};
                if (FAILED(enumerator_->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, devices.put())) ||
                    FAILED(devices->GetCount(&count))) continue;
                for (UINT i = 0; i < count; ++i) {
                    com_ptr<IMMDevice> device;
                    if (SUCCEEDED(devices->Item(i, device.put()))) Sessions(card, device.get(), flow == eCapture);
                }
            }
        }
        card.active = !card.channels.empty();
        if (card.detail.empty()) card.detail = L"Audio";
        return card;
    }

    void Set(const std::wstring& key, double level) {
        const float scalar = static_cast<float>(std::clamp(level, 0., 1.));
        HRESULT result = S_FALSE;
        if (auto master = masters_.find(key); master != masters_.end())
            result = master->second->SetMasterVolumeLevelScalar(scalar, nullptr);
        else if (auto app = sessions_.find(key); app != sessions_.end())
            result = app->second->SetMasterVolume(scalar, nullptr);
        if (FAILED(result)) Wh_Log(L"Core Audio write failed (0x%08X)", static_cast<unsigned>(result));
    }
};

// CPU and GPU via PDH, RAM via GlobalMemoryStatusEx, temperatures via WDDM/NVML -

class NvidiaTemperature {
    HMODULE library_{};
    bool attempted_{};
    bool initialized_{};
    using Init = int (*)();
    using Shutdown = int (*)();
    using Count = int (*)(unsigned*);
    using Handle = int (*)(unsigned, void**);
    using Temperature = int (*)(void*, unsigned, unsigned*);
    Shutdown shutdown_{};
    Count count_{};
    Handle handle_{};
    Temperature temperature_{};

public:
    ~NvidiaTemperature() {
        if (initialized_) shutdown_();
        if (library_) FreeLibrary(library_);
    }

    int Read() {
        if (!attempted_) {
            attempted_ = true;
            library_ = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!library_) return -1;
            auto init = reinterpret_cast<Init>(GetProcAddress(library_, "nvmlInit_v2"));
            shutdown_ = reinterpret_cast<Shutdown>(GetProcAddress(library_, "nvmlShutdown"));
            count_ = reinterpret_cast<Count>(GetProcAddress(library_, "nvmlDeviceGetCount_v2"));
            handle_ = reinterpret_cast<Handle>(GetProcAddress(library_, "nvmlDeviceGetHandleByIndex_v2"));
            temperature_ = reinterpret_cast<Temperature>(GetProcAddress(library_, "nvmlDeviceGetTemperature"));
            initialized_ = init && shutdown_ && count_ && handle_ && temperature_ && init() == 0;
        }
        unsigned count{};
        if (!initialized_ || count_(&count) != 0) return -1;
        int maximum = -1;
        for (unsigned index = 0; index < std::min(count, 32u); ++index) {
            void* device{};
            unsigned celsius{};
            // NVML_TEMPERATURE_GPU is sensor 0.
            if (handle_(index, &device) == 0 && temperature_(device, 0, &celsius) == 0 && celsius <= 150)
                maximum = std::max(maximum, static_cast<int>(celsius));
        }
        return maximum;
    }
};

std::wstring Percent(double value) {
    return value < 0 ? L"–" : std::to_wstring(std::lround(std::clamp(value, 0.0, 100.0))) + L" %";
}

class PerformanceModule {
    struct Traffic { ULONG64 received, sent; };
    std::map<ULONG64, Traffic> previousTraffic_;
    ULONGLONG sampledAt_{};
    std::array<float, 40> history_{};

    void Network(Card& card) {
        MIB_IF_TABLE2* table = nullptr;
        if (GetIfTable2(&table) != NO_ERROR) return;
        std::unique_ptr<MIB_IF_TABLE2, decltype(&FreeMibTable)> release(table, FreeMibTable);
        const auto now = GetTickCount64();
        std::map<ULONG64, Traffic> current;
        double down = 0, up = 0;
        bool measured = false;
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const auto& row = table->Table[i];
            if (row.OperStatus != IfOperStatusUp || !row.InterfaceAndOperStatusFlags.HardwareInterface)
                continue;
            const auto id = row.InterfaceLuid.Value;
            current[id] = {row.InOctets, row.OutOctets};
            auto old = previousTraffic_.find(id);
            if (old == previousTraffic_.end() || row.InOctets < old->second.received ||
                row.OutOctets < old->second.sent) continue;
            down += row.InOctets - old->second.received;
            up += row.OutOctets - old->second.sent;
            measured = true;
        }
        previousTraffic_ = std::move(current);
        const double seconds = (now - sampledAt_) / 1000.;
        sampledAt_ = now;
        if (!measured || seconds <= 0) return;
        down /= seconds * 1048576;
        up /= seconds * 1048576;
        std::rotate(history_.begin(), history_.begin() + 1, history_.end());
        history_.back() = static_cast<float>(down + up);
        wchar_t label[80]{};
        swprintf_s(label, L"↓ %.2f MiB/s", down);
        card.title = label;
        swprintf_s(label, L"↑ %.2f MiB/s", up);
        card.detail = label;
    }

    PDH_HQUERY query_{};
    PDH_HCOUNTER cpu_{}, gpu_{}, memory_{};
    DXGI_ADAPTER_DESC1 adapter_{};
    std::wstring adapterKey_;
    int gpuTemp_{-1};
    unsigned nvidiaCount_{};
    ULONGLONG nextGpuTemp_{}, nextAdapterCheck_{};
    com_ptr<IDXGIFactory1> factory_;

    NvidiaTemperature nvidia_;
    void SelectAdapter() {
        factory_ = nullptr;
        adapterKey_.clear();
        adapter_ = {};
        gpuTemp_ = -1;
        nextGpuTemp_ = 0;
        nvidiaCount_ = 0;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory_.put())))) return;
        for (UINT index = 0; ; ++index) {
            com_ptr<IDXGIAdapter1> gpu;
            if (FAILED(factory_->EnumAdapters1(index, gpu.put()))) break;
            DXGI_ADAPTER_DESC1 desc{};
            if (FAILED(gpu->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) continue;
            if (desc.VendorId == 0x10de) ++nvidiaCount_;
            if (adapter_.Description[0] && desc.DedicatedVideoMemory <= adapter_.DedicatedVideoMemory)
                continue;
            adapter_ = desc;
            wchar_t key[64]{};
            swprintf_s(key, L"luid_0x%08lx_0x%08lx_phys_0",
                       static_cast<ULONG>(desc.AdapterLuid.HighPart), desc.AdapterLuid.LowPart);
            adapterKey_ = key;
        }
    }

    int AdapterTemperature() const {
        if (adapterKey_.empty()) return -1;
#ifdef _WIN64
        // ABI from d3dkmthk.h, omitted by the Windhawk MinGW SDK.
        struct OpenArgs { LUID luid; UINT handle; };
        struct PerfData {
            UINT physicalIndex;
            alignas(8) UINT64 frequenciesAndBandwidth[5];
            ULONG fan, power, temperature;
            BYTE powerOverride;
        };
        struct QueryArgs { UINT handle, type; void* data; UINT size; };
        static_assert(offsetof(PerfData, temperature) == 56 && sizeof(PerfData) == 64);
        HMODULE gdi = GetModuleHandleW(L"gdi32.dll");
        if (!gdi) return -1;
        auto open = reinterpret_cast<LONG(WINAPI*)(OpenArgs*)>(
            GetProcAddress(gdi, "D3DKMTOpenAdapterFromLuid"));
        auto query = reinterpret_cast<LONG(WINAPI*)(QueryArgs*)>(
            GetProcAddress(gdi, "D3DKMTQueryAdapterInfo"));
        auto close = reinterpret_cast<LONG(WINAPI*)(const UINT*)>(
            GetProcAddress(gdi, "D3DKMTCloseAdapter"));
        OpenArgs args{adapter_.AdapterLuid, 0};
        if (!open || !query || !close || open(&args) < 0) return -1;
        PerfData data{};
        constexpr UINT adapterPerfData = 62;
        QueryArgs request{args.handle, adapterPerfData, &data, sizeof(data)};
        auto status = query(&request);
        close(&args.handle);
        if (status >= 0 && data.temperature > 0 && data.temperature <= 1500)
            return static_cast<int>((data.temperature + 5) / 10);
#endif
        return -1;
    }

    double GpuCounter(PDH_HCOUNTER counter) const {
        if (!counter || adapterKey_.empty()) return -1;

        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, nullptr) !=
            PDH_MORE_DATA || !size || size > 4 * 1024 * 1024) return -1;
        std::vector<std::max_align_t> buffer((size + sizeof(std::max_align_t) - 1) /
                                           sizeof(std::max_align_t));
        auto items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, items) != ERROR_SUCCESS)
            return -1;
        std::map<std::wstring, double> engines;
        for (DWORD i = 0; i < count; ++i) {
            const auto& item = items[i];
            if (item.FmtValue.CStatus > 1 || !item.szName) continue;
            std::wstring name = item.szName;
            if (Lower(name).find(adapterKey_) == std::wstring::npos) continue;
            if (counter == memory_) return item.FmtValue.doubleValue;
            auto adapter = name.find(L"_luid_");
            if (adapter != std::wstring::npos)
                engines[name.substr(adapter)] += item.FmtValue.doubleValue;
        }
        double maximum = -1;
        for (const auto& entry : engines) maximum = std::max(maximum, entry.second);
        return maximum;
    }

public:
    PerformanceModule() {
        if (PdhOpenQueryW(nullptr, 0, &query_) == ERROR_SUCCESS) {
            PdhAddEnglishCounterW(query_, L"\\Processor(_Total)\\% Processor Time", 0, &cpu_);
            PdhAddEnglishCounterW(query_, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu_);
            PdhAddEnglishCounterW(query_, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &memory_);
            PdhCollectQueryData(query_);
        }
    }

    ~PerformanceModule() {
        if (query_) PdhCloseQuery(query_);
    }

    Card Read() {
        const auto now = GetTickCount64();
        if (now >= nextAdapterCheck_) {
            nextAdapterCheck_ = now + 15000;
            if (!factory_ || !factory_->IsCurrent()) SelectAdapter();
        }
        if (now >= nextGpuTemp_) {
            nextGpuTemp_ = now + 5000;
            gpuTemp_ = AdapterTemperature();
            if (gpuTemp_ < 0 && adapter_.VendorId == 0x10de && nvidiaCount_ == 1)
                gpuTemp_ = nvidia_.Read();
        }
        double cpu = -1, gpu = -1, ram = -1, dedicated = -1;
        if (query_ && PdhCollectQueryData(query_) == ERROR_SUCCESS) {
            PDH_FMT_COUNTERVALUE value{};
            if (cpu_ && PdhGetFormattedCounterValue(cpu_, PDH_FMT_DOUBLE, nullptr, &value) ==
                ERROR_SUCCESS && value.CStatus <= 1) cpu = value.doubleValue;
            gpu = GpuCounter(gpu_);
            dedicated = GpuCounter(memory_);
        }
        MEMORYSTATUSEX memory{sizeof(memory)};
        if (GlobalMemoryStatusEx(&memory)) ram = memory.dwMemoryLoad;
        Card card{L"↓ –", L"↑ –"};
        Network(card);
        SYSTEM_INFO system{};
        GetNativeSystemInfo(&system);
        card.cpuInfo = std::to_wstring(system.dwNumberOfProcessors) + L" Threads";
        if (memory.ullTotalPhys) {
            wchar_t label[64]{};
            swprintf_s(label, L"%.1f/%.0f GiB", (memory.ullTotalPhys - memory.ullAvailPhys) / 1073741824.,
                       memory.ullTotalPhys / 1073741824.);
            card.ramInfo = label;
        }
        card.history = history_;
        card.note = adapter_.Description;
        // Prefer a short model label for narrow columns.
        for (auto prefix : {L"NVIDIA GeForce ", L"AMD Radeon ", L"Intel(R) "}) {
            if (card.note.starts_with(prefix)) card.note.erase(0, wcslen(prefix));
        }
        card.gpuTemp = gpuTemp_;
        if (adapter_.DedicatedVideoMemory) {
            card.vramTotal = adapter_.DedicatedVideoMemory / 1073741824.;
            if (dedicated >= 0) card.vramUsed = dedicated / 1073741824.;
        }
        card.usage = {cpu, ram, gpu};
        return card;
    }

};

// Downloads via BITS and recent browser partial files -------------------------

class DownloadModule {
    com_ptr<IBackgroundCopyManager> manager_;
    ULONGLONG nextConnect_{};

    Card previous_;
    com_ptr<IBackgroundCopyJob> selectedJob_;

    bool TransferFinished() const {
        if (selectedJob_) {
            BG_JOB_STATE state{};
            return SUCCEEDED(selectedJob_->GetState(&state)) &&
                   (state == BG_JOB_STATE_TRANSFERRED || state == BG_JOB_STATE_ACKNOWLEDGED);
        }
        // Only infer a browser completion when a matching final file appeared.
        fs::path partial(previous_.key);
        std::error_code ec;
        if (fs::exists(partial, ec) || ec) return false;
        auto finalPath = partial.replace_extension();
        if (!fs::is_regular_file(finalPath, ec)) return false;
        auto written = fs::last_write_time(finalPath, ec);
        return !ec && written > fs::file_time_type::clock::now() - std::chrono::seconds(10);
    }

    Card Bits() {
        if (!manager_ && GetTickCount64() >= nextConnect_) {
            nextConnect_ = GetTickCount64() + 30000;
            CoCreateInstance(__uuidof(BackgroundCopyManager), nullptr, CLSCTX_LOCAL_SERVER,
                             IID_PPV_ARGS(manager_.put()));
        }
        com_ptr<IEnumBackgroundCopyJobs> jobs;
        if (!manager_) return {};
        if (FAILED(manager_->EnumJobs(0, jobs.put()))) {
            manager_ = nullptr;
            return {};
        }
        for (int i = 0; i < 64; ++i) {
            com_ptr<IBackgroundCopyJob> job;
            ULONG count = 0;
            if (FAILED(jobs->Next(1, job.put(), &count)) || !count) break;
            BG_JOB_STATE state{};
            BG_JOB_TYPE type{};
            BG_JOB_PROGRESS progress{};
            if (FAILED(job->GetType(&type)) || type != BG_JOB_TYPE_DOWNLOAD ||
                FAILED(job->GetState(&state)) ||
                (state != BG_JOB_STATE_TRANSFERRING && state != BG_JOB_STATE_CONNECTING &&
                 state != BG_JOB_STATE_QUEUED) || FAILED(job->GetProgress(&progress))) continue;
            LPWSTR name = nullptr;
            job->GetDisplayName(&name);
            Card card{name ? name : L"BITS-Download", L"Windows BITS"};
            CoTaskMemFree(name);
            if (progress.BytesTotal != BG_SIZE_UNKNOWN && progress.BytesTotal) {
                card.level = std::clamp(static_cast<double>(progress.BytesTransferred) /
                                        progress.BytesTotal, 0.0, 1.0);
                card.note = Percent(card.level * 100);
            }
            GUID guid{};
            wchar_t key[40]{};
            if (SUCCEEDED(job->GetId(&guid))) StringFromGUID2(guid, key, 40);
            selectedJob_ = job;
            card.key = key;
            card.active = true;
            return card;
        }
        return {};
    }

    static Card Browser(const fs::path& folder) {
        if (folder.empty()) return {};
        std::error_code ec;
        fs::directory_iterator item(folder, fs::directory_options::skip_permission_denied, ec), end;
        fs::path latest;
        fs::file_time_type latestStamp{};
        const auto cutoff = fs::file_time_type::clock::now() - std::chrono::minutes(2);
        for (int i = 0; !ec && item != end && i < 4096; ++i, item.increment(ec)) {
            auto suffix = Lower(item->path().extension().native());
            if (suffix != L".crdownload" && suffix != L".part") continue;
            std::error_code fileError;
            if (!item->is_regular_file(fileError)) continue;
            const auto stamp = item->last_write_time(fileError);
            if (!fileError && stamp > cutoff && (latest.empty() || stamp > latestStamp)) {
                latest = item->path();
                latestStamp = stamp;
            }
        }
        if (latest.empty()) return {};
        Card card{latest.stem().native(), L"Browser-Teildatei", L"Gesamtgröße unbekannt"};
        auto size = fs::file_size(latest, ec);
        if (!ec) card.note = std::to_wstring(size / 1024) + L" KiB · Gesamtgröße unbekannt";
        card.key = latest.native();
        card.active = true;
        return card;
    }

public:
    Card Read(const Settings& settings) {
        bool finished = previous_.active && TransferFinished();
        selectedJob_ = nullptr;
        auto card = Browser(settings.downloads);
        if (!card.active) card = Bits();
        if (card.active) {
            previous_ = card;
            return card;
        }
        if (previous_.active) {
            previous_.active = false;
            if (!finished) {
                previous_ = {};
                return {};
            }
            previous_.detail = L"Download abgeschlossen";
            previous_.note = L"100 %";
            previous_.level = 1;
        }
        if (!previous_.key.empty()) return previous_;
        return {};
    }
};

// Worker lifecycle and the snapshot passed to the window thread ---------------

struct Command {
    Action action;
    std::wstring key;
    double level{};
};

struct Shared {
    std::mutex lock;
    Settings settings;
    Snapshot data;
    std::vector<Command> commands;
    HANDLE stop{}, wake{}, weatherWake{}, systemVisible{}, uiThread{};
    Card weather, system;
    std::atomic_bool mixerVisible{};
    HWND window{};
};

Shared shared;

// The system bridge is compiled into the mod and shares immutable snapshots.
DWORD WINAPI SystemBridge(void*) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    try {
        HANDLE events[]{shared.stop, shared.systemVisible};
        while (WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1) {
            // Release DXGI, PDH and NVML when the panel has been left.
            PerformanceModule perf;
            while (WaitForSingleObject(shared.systemVisible, 0) == WAIT_OBJECT_0) {
                auto values = perf.Read();
                {
                    std::lock_guard guard(shared.lock);
                    shared.system = std::move(values);
                }
                SetEvent(shared.wake);
                if (WaitForSingleObject(shared.stop, 1000) != WAIT_TIMEOUT) break;
            }
        }
    } catch (...) {
        Wh_Log(L"System bridge stopped after a provider failure");
    }
    CoUninitialize();
    return 0;
}

// Weather requests run independently of playback, telemetry and input.
using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

std::wstring FetchWeather(const std::wstring& coordinates) {
    auto comma = coordinates.find(L',');
    if (comma == std::wstring::npos || coordinates.size() > 48 ||
        coordinates.find_first_not_of(L"0123456789.,-") != std::wstring::npos ||
        coordinates.find(L',', comma + 1) != std::wstring::npos) return {};
    auto path = L"/v1/forecast?latitude=" + coordinates.substr(0, comma) +
        L"&longitude=" + coordinates.substr(comma + 1) +
        L"&current=temperature_2m,weather_code,is_day";
    HttpHandle session(WinHttpOpen(L"Island/0.4", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        nullptr, nullptr, 0), WinHttpCloseHandle);
    if (!session || !WinHttpSetTimeouts(session.get(), 3000, 3000, 4000, 4000)) return {};
    HttpHandle host(WinHttpConnect(session.get(), L"api.open-meteo.com",
        INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle);
    if (!host) return {};
    HttpHandle request(WinHttpOpenRequest(host.get(), L"GET", path.c_str(), nullptr,
        nullptr, nullptr, WINHTTP_FLAG_SECURE), WinHttpCloseHandle);
    if (!request || !WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr)) return {};
    DWORD status{}, size = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        nullptr, &status, &size, nullptr) || status != 200) return {};
    std::string body;
    char bytes[2048];
    DWORD read{};
    while (body.size() < 32768 && WaitForSingleObject(shared.stop, 0) == WAIT_TIMEOUT) {
        if (!WinHttpReadData(request.get(), bytes, sizeof(bytes), &read)) return {};
        if (!read) return Utf8(body);
        body.append(bytes, read);
    }
    return {};
}

Card WeatherCard(const std::wstring& city, const std::wstring& body) {
    Card card;
    try {
        auto current = winrt::Windows::Data::Json::JsonObject::Parse(body).GetNamedObject(L"current");
        int code = static_cast<int>(current.GetNamedNumber(L"weather_code"));
        bool daylight = current.GetNamedNumber(L"is_day") != 0;
        card.daylight = daylight;
        card.weatherCode = code;
        card.note = std::to_wstring(std::lround(current.GetNamedNumber(L"temperature_2m"))) + L" °C";
        card.key = code == 0 ? (daylight ? L"Sonnig" : L"Klar") :
                   code < 4 ? L"Bewölkt" : code < 50 ? L"Nebel" :
                   code >= 95 ? L"Gewitter" : (code >= 71 && code <= 77) || code == 85 || code == 86
                   ? L"Schnee" : L"Regen";
        card.appId = city;
        card.active = true;
    } catch (const winrt::hresult_error&) {}
    return card;
}

DWORD WINAPI WeatherWorker(void*) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    HANDLE events[]{shared.stop, shared.weatherWake};
    try {
        for (;;) {
            std::wstring location;
            {
                std::lock_guard guard(shared.lock);
                location = shared.settings.location;
            }
            DWORD delay = INFINITE;
            Card card;
            if (!location.empty()) {
                auto split = location.find(L',');
                auto city = location.substr(0, split);
                auto coords = split == std::wstring::npos ? L"" : location.substr(split + 1);
                coords.erase(std::remove(coords.begin(), coords.end(), L' '), coords.end());
                wchar_t cached[4096]{};
                Wh_GetStringValue(L"forecast", cached, ARRAYSIZE(cached));
                std::wistringstream stream(cached);
                std::wstring saved, body;
                long long stamp{};
                stream >> stamp >> saved;
                std::getline(stream >> std::ws, body, L'\0');
                auto age = std::time(nullptr) - stamp;
                if (saved == coords && age >= 0 && age < 86400) card = WeatherCard(city, body);
                if (card.active && age < 900) {
                    delay = static_cast<DWORD>((900 - age) * 1000);
                } else {
                    auto fresh = FetchWeather(coords);
                    Card result = WeatherCard(city, fresh);
                    if (result.active) {
                        card = result;
                        delay = 900000;
                        auto value = std::to_wstring(std::time(nullptr)) + L" " + coords + L" " + fresh;
                        if (value.size() < ARRAYSIZE(cached)) Wh_SetStringValue(L"forecast", value.c_str());
                    } else {
                        delay = 300000;
                        if (card.active) card.appId += L" · vor " + std::to_wstring(age / 60) + L" Min.";
                        else card.note = L"Wetter nicht verfügbar";
                    }
                }
            }
            {
                std::lock_guard guard(shared.lock);
                if (location == shared.settings.location) shared.weather = card;
            }
            SetEvent(shared.wake);
            auto result = WaitForMultipleObjects(2, events, FALSE, delay);
            if (result != WAIT_TIMEOUT && result != WAIT_OBJECT_0 + 1) break;
        }
    } catch (...) {
        Wh_Log(L"Weather worker stopped");
    }
    RoUninitialize();
    return 0;
}

// All six presets observe Central European civil time, including daylight saving.
SYSTEMTIME CityTime(const std::wstring& location) {
    static const auto zone = [] {
        DYNAMIC_TIME_ZONE_INFORMATION info{};
        for (DWORD i = 0; EnumDynamicTimeZoneInformation(i, &info) == ERROR_SUCCESS; ++i) {
            if (wcscmp(info.TimeZoneKeyName, L"W. Europe Standard Time") == 0) {
                info.DynamicDaylightTimeDisabled = FALSE;
                return info;
            }
        }
        return DYNAMIC_TIME_ZONE_INFORMATION{};
    }();
    SYSTEMTIME local{}, utc{};
    GetSystemTime(&utc);
    if (location.empty() || !zone.TimeZoneKeyName[0] ||
        !SystemTimeToTzSpecificLocalTimeEx(&zone, &utc, &local)) GetLocalTime(&local);
    return local;
}

DWORD WINAPI Worker(void* argument) {
    const auto window = static_cast<HWND>(argument);
    const auto apartment = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(apartment)) return 1;
    try {
        NotificationModule notifications;
        MediaModule media;
        VolumeModule volume;
        DownloadModule downloads;
        Settings settings;
        Snapshot data;
        bool first = true;
        ULONGLONG nextMedia = 0, nextSystem = 0;
        bool attemptedBridge = false;
        HANDLE events[]{shared.stop, shared.wake};
        while (WaitForSingleObject(shared.stop, 0) != WAIT_OBJECT_0) {
            std::vector<Command> commands;
            {
                std::lock_guard guard(shared.lock);
                settings = shared.settings;
                data[Home] = shared.weather;
                data[Performance] = shared.system;
                commands.swap(shared.commands);
            }
            for (const auto& command : commands) {
                switch (command.action) {
                    case Action::Dismiss: notifications.Dismiss(settings, command.key); break;
                    case Action::VolumeLevel: volume.Set(command.key, command.level); break;
                    default: media.Control(command.action, command.key); break;
                }
            }
            const auto now = GetTickCount64();
            auto local = CityTime(settings.location);
            data[Home].hour = local.wHour;
            if (data[Home].appId.empty()) data[Home].appId = settings.location.substr(0, settings.location.find(L','));
            wchar_t clock[16]{}, date[100]{};
            GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &local, L"HH:mm", clock, 16);
            GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &local, L"dddd, d. MMMM", date, 100, nullptr);
            data[Home].title = clock;
            data[Home].detail = date;
            data[Notifications] = settings.notificationAccess == L"enabled"
                                ? notifications.Read(settings) : Card{};
            if (settings.notificationAccess == L"enabled" && !data[Notifications].active && !settings.bridge.empty()) {
                auto id = settings.bridge.parent_path().filename().native();
                if (!attemptedBridge && settings.startNotificationBridge &&
                    id.starts_with(L"IslandNotificationBridge_")) {
                    attemptedBridge = true;
                    std::error_code ec;
                    const auto stamp = fs::last_write_time(settings.bridge / L"notifications.tsv", ec);
                    if (ec || fs::file_time_type::clock::now() - stamp > std::chrono::seconds(15))
                        StartBridge(settings, false);
                }
            }
            data[Volume] = volume.Read(shared.mixerVisible.load());
            if (first || now >= nextMedia || std::any_of(commands.begin(), commands.end(),
                [](const Command& cmd) { return cmd.action == Action::Toggle ||
                    cmd.action == Action::Next || cmd.action == Action::Previous; })) {
                data[Media] = media.Read();
                nextMedia = now + 1000;
            }
            if (first || now >= nextSystem) {
                data[Downloads] = downloads.Read(settings);
                nextSystem = now + 1000;
            }
            first = false;
            bool changed;
            {
                std::lock_guard guard(shared.lock);
                changed = shared.data != data;
                if (changed) shared.data = data;
            }
            if (changed) PostMessageW(window, kData, 0, 0);
            if (WaitForMultipleObjects(2, events, FALSE, 500) == WAIT_OBJECT_0) break;
        }
    } catch (...) {
        Wh_Log(L"Overlay data worker stopped after an unexpected error");
    }
    RoUninitialize();
    return 0;
}

// Layered island window -------------------------------------------------------

constexpr int kSmallWidth = 210, kSmallHeight = 42;
constexpr int kWideWidth = 560, kWideHeight = 190;
constexpr UINT_PTR kFrameTimer = 1;
constexpr int kHotkeyPrevious = 101, kHotkeyNext = 102;

void Outline(GraphicsPath& path, const RectF& rect, float radius) {
    const auto d = std::min({radius * 2, rect.Width, rect.Height});
    path.AddArc(rect.X, rect.Y, d, d, 180, 90);
    path.AddArc(rect.GetRight() - d, rect.Y, d, d, 270, 90);
    path.AddArc(rect.GetRight() - d, rect.GetBottom() - d, d, d, 0, 90);
    path.AddArc(rect.X, rect.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
}

void Glass(Graphics& graphics, float width, float height, float radius) {
    // Layered windows support per-pixel alpha. Keep the shadow inside the silhouette.
    GraphicsPath shape;
    Outline(shape, RectF(.7f, .7f, width - 1.4f, height - 1.4f), radius);
    LinearGradientBrush tint(PointF(0, 0), PointF(width * .18f, height),
                             Color(191, 26, 34, 49), Color(219, 6, 8, 15));
    graphics.FillPath(&tint, &shape);
    const auto state = graphics.Save();
    graphics.SetClip(&shape);
    LinearGradientBrush light(PointF(0, 0), PointF(0, height * .48f),
                              Color(39, 203, 236, 255), Color(0, 181, 207, 255));
    graphics.FillRectangle(&light, 0.f, 0.f, width, height * .47f);
    LinearGradientBrush shade(PointF(0, height - 10), PointF(0, height),
                              Color(0, 0, 0, 0), Color(96, 0, 0, 0));
    graphics.FillRectangle(&shade, 0.f, height - 10, width, 10.f);
    graphics.Restore(state);
    LinearGradientBrush rim(PointF(0, 0), PointF(0, height),
                            Color(134, 212, 238, 255), Color(32, 181, 154, 255));
    Pen border(&rim, 1.f);
    graphics.DrawPath(&border, &shape);
}

void Rounded(Graphics& graphics, const RectF& rect, float radius, Color color) {
    GraphicsPath path;
    Outline(path, rect, radius);
    SolidBrush brush(color);
    graphics.FillPath(&brush, &path);
}

void Label(Graphics& graphics, const std::wstring& text, const RectF& box,
           float size = 14, bool bold = false, BYTE opacity = 255,
           bool center = false, bool dim = false) {
    if (!opacity || text.empty() || box.Width <= 0) return;
    Font font(L"Segoe UI", size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat format;
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetLineAlignment(StringAlignmentCenter);
    if (center) format.SetAlignment(StringAlignmentCenter);
    SolidBrush brush(dim ? Color(opacity, 165, 175, 194) : Color(opacity, 244, 246, 251));
    graphics.DrawString(text.c_str(), static_cast<INT>(text.size()), &font, box, &format, &brush);
}

// Reuse one premultiplied Direct2D target per UI thread. GDI+ remains the fallback.
class GlassLayer {
    com_ptr<ID2D1Factory> factory_;
    com_ptr<ID2D1DCRenderTarget> target_;
    com_ptr<ID2D1LinearGradientBrush> tint_, edge_;

    bool Brush(const D2D1_GRADIENT_STOP (&stops)[3], com_ptr<ID2D1LinearGradientBrush>& brush) {
        com_ptr<ID2D1GradientStopCollection> collection;
        if (FAILED(target_->CreateGradientStopCollection(stops, 3, collection.put()))) return false;
        return SUCCEEDED(target_->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties({0, 0}, {0, 1}), collection.get(), brush.put()));
    }

    bool Create() {
        if (!factory_) return false;
        auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        if (FAILED(factory_->CreateDCRenderTarget(&props, target_.put()))) return false;
        const D2D1_GRADIENT_STOP fill[] = {
            {0, {.028f, .035f, .052f, .94f}}, {.45f, {.012f, .015f, .024f, .965f}},
            {1, {.004f, .005f, .012f, .98f}}};
        const D2D1_GRADIENT_STOP edge[] = {
            {0, {.85f, .94f, 1, .57f}}, {.48f, {.66f, .77f, 1, .17f}},
            {1, {.74f, .65f, 1, .25f}}};
        return Brush(fill, tint_) && Brush(edge, edge_);
    }

public:
    GlassLayer() {
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory_.put());
    }

    bool Paint(HDC dc, int width, int height, float radius, float scale) {
        RECT region{0, 0, width, height};
        if (!target_ && !Create()) {
            target_ = nullptr;
            tint_ = nullptr;
            factory_ = nullptr;
            return false;
        }
        if (FAILED(target_->BindDC(dc, &region))) return false;
        auto rect = D2D1::RoundedRect(D2D1::RectF(scale, scale, width - scale, height - scale),
                                      radius * scale, radius * scale);
        tint_->SetEndPoint({0, float(height)});
        edge_->SetEndPoint({0, float(height)});
        target_->BeginDraw();
        target_->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
        target_->FillRoundedRectangle(rect, tint_.get());
        target_->DrawRoundedRectangle(rect, edge_.get(), scale);
        if (SUCCEEDED(target_->EndDraw())) return true;
        edge_ = nullptr;
        tint_ = nullptr;
        target_ = nullptr;
        return false;
    }
};

struct Surface {
    HDC dc{};
    HBITMAP bitmap{};
    HGDIOBJ original{};
    void* bits{};
    int width{}, height{};

    ~Surface() { Clear(); }

    void Clear() {
        if (original) SelectObject(dc, original);
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
        dc = nullptr;
        bitmap = nullptr;
        original = nullptr;
        bits = nullptr;
    }

    bool Ensure(int w, int h) {
        if (bits && width == w && height == h) return true;
        Clear();
        width = w;
        height = h;
        dc = CreateCompatibleDC(nullptr);
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap || !dc) {
            Clear();
            return false;
        }
        original = SelectObject(dc, bitmap);
        if (!original) {
            Clear();
            return false;
        }
        return true;
    }
};

struct Artwork {
    std::shared_ptr<const Bytes> source;
    com_ptr<IStream> stream;
    std::unique_ptr<Image> image;

    Image* Get(const std::shared_ptr<const Bytes>& bytes) {
        if (source == bytes) return image.get();
        image.reset();
        stream = nullptr;
        source = bytes;
        if (!bytes || bytes->empty()) return nullptr;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.put()))) return nullptr;
        ULONG written = 0;
        const auto size = static_cast<ULONG>(bytes->size());
        if (FAILED(stream->Write(bytes->data(), size, &written)) || written != size ||
            FAILED(stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr))) return nullptr;
        std::unique_ptr<Image> decoded(Image::FromStream(stream.get(), FALSE));
        if (decoded && decoded->GetLastStatus() == Ok &&
            decoded->GetWidth() <= 4096 && decoded->GetHeight() <= 4096) image = std::move(decoded);
        return image.get();
    }
};

float Ease(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// OLE clipboard and drop objects are only used on the STA window thread.
constexpr UINT_PTR kClipboardTimer = 2;

struct ClipboardPreview {
    std::wstring heading;
    std::vector<std::wstring> files;
    Bytes payload;
    UINT format{};
    std::array<std::wstring, 3> lines;
    std::unique_ptr<Bitmap> thumbnail;

    bool ImagePreview(Bitmap& image) {
        const UINT w = image.GetWidth(), h = image.GetHeight();
        if (!w || !h || uint64_t(w) * h > 32000000) return false;
        float scale = std::min({1.f, 352.f / w, 208.f / h});
        auto result = std::make_unique<Bitmap>(std::max(1, int(w * scale)), std::max(1, int(h * scale)));
        Graphics g(result.get());
        g.SetInterpolationMode(InterpolationModeBilinear);
        if (g.DrawImage(&image, Rect(0, 0, result->GetWidth(), result->GetHeight())) != Ok)
            return false;
        heading = L"Bild";
        lines[0] = std::to_wstring(w) + L" × " + std::to_wstring(h) + L" px";
        thumbnail = std::move(result);
        return true;
    }

    bool ReadDib(const BYTE* bytes, size_t size) {
        if (size < sizeof(BITMAPINFOHEADER)) return false;
        const auto* info = reinterpret_cast<const BITMAPINFO*>(bytes);
        const auto& h = info->bmiHeader;
        if ((h.biSize != 40 && h.biSize != 108 && h.biSize != 124) ||
            h.biSize > size || h.biPlanes != 1 || h.biClrUsed ||
            h.biWidth <= 0 || !h.biHeight || h.biHeight == LONG_MIN ||
            (h.biBitCount != 24 && h.biBitCount != 32) ||
            (h.biCompression != BI_RGB && h.biCompression != BI_BITFIELDS)) return false;
        const size_t offset = h.biSize + ((h.biSize == 40 && h.biCompression == BI_BITFIELDS) ? 12 : 0);
        const UINT rows = std::abs(h.biHeight);
        const uint64_t stride = ((uint64_t(h.biWidth) * h.biBitCount + 31) / 32) * 4;
        if (offset > size || uint64_t(h.biWidth) * rows > 32000000 || stride * rows > size - offset)
            return false;
        Bitmap image(info, const_cast<BYTE*>(bytes + offset));
        return ImagePreview(image);
    }

    bool ReadGlobal(CLIPFORMAT format, HGLOBAL handle, bool dropped) {
        if (format == CF_HDROP) {
            HDROP paths = reinterpret_cast<HDROP>(handle);
            UINT count = DragQueryFileW(paths, 0xffffffff, nullptr, 0);
            if (!count) return false;
            heading = count == 1 ? L"1 Datei" : std::to_wstring(count) + L" Dateien";
            for (UINT i = 0; i < std::min(count, dropped ? 18u : 3u); ++i) {
                UINT n = DragQueryFileW(paths, i, nullptr, 0);
                if (!n || n > 32767) continue;
                std::wstring path(n + 1, 0);
                path.resize(DragQueryFileW(paths, i, path.data(), n + 1));
                if (i < lines.size()) lines[i] = fs::path(path).filename().native();
                if (dropped) files.push_back(std::move(path));
            }
            return !dropped || !files.empty();
        }
        size_t size = GlobalSize(handle);
        auto bytes = static_cast<const BYTE*>(GlobalLock(handle));
        if (!bytes) return false;
        struct Unlock {
            HGLOBAL value;
            ~Unlock() { GlobalUnlock(value); }
        } unlock{handle};
        if (format == CF_UNICODETEXT) {
            const auto* data = reinterpret_cast<const wchar_t*>(bytes);
            std::wstring text(data, wcsnlen(data, std::min<size_t>(size / sizeof(wchar_t), 2048)));
            if (text.empty()) return false;
            heading = L"Text";
            std::replace(text.begin(), text.end(), L'\t', L' ');
            std::wistringstream stream(text);
            for (auto& line : lines) {
                if (!std::getline(stream, line)) break;
                if (!line.empty() && line.back() == L'\r') line.pop_back();
            }
            return true;
        }
        if (format == CF_DIB || format == CF_DIBV5) return ReadDib(bytes, size);
        if (size < 24 || size > 16000000 || memcmp(bytes, "\x89PNG\r\n\x1a\n", 8)) return false;
        auto dimension = [](const BYTE* p) {
            return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
        };
        if (uint64_t(dimension(bytes + 16)) * dimension(bytes + 20) > 32000000) return false;
        com_ptr<IStream> stream;
        if (FAILED(CreateStreamOnHGlobal(handle, FALSE, stream.put()))) return false;
        Bitmap image(stream.get());
        return ImagePreview(image);
    }

    static std::array<CLIPFORMAT, 6> Formats() {
        static const auto png = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"PNG"));
        return {CF_HDROP, png, CF_DIBV5, CF_DIB, CF_BITMAP, CF_UNICODETEXT};
    }

    bool Read(IDataObject* source, bool probe = false, bool dropped = false) {
        for (auto format : Formats()) {
            if (!format) continue;
            FORMATETC request{format, nullptr, DVASPECT_CONTENT, -1,
                              format == CF_BITMAP ? DWORD(TYMED_GDI) : DWORD(TYMED_HGLOBAL)};
            if (source->QueryGetData(&request) != S_OK) continue;
            if (probe) return true;
            STGMEDIUM medium{};
            if (FAILED(source->GetData(&request, &medium))) continue;
            struct ReleaseData {
                STGMEDIUM& value;
                ~ReleaseData() { ReleaseStgMedium(&value); }
            } release{medium};
            if (medium.tymed != request.tymed) continue;
            if (format == CF_BITMAP) {
                Bitmap image(medium.hBitmap, nullptr);
                if (!ImagePreview(image)) continue;
                if (!dropped) return true;
                const UINT w = image.GetWidth(), h = image.GetHeight();
                if (uint64_t(w) * h > 8000000) continue;
                BITMAPINFO info{};
                auto& header = info.bmiHeader;
                header.biSize = sizeof(header);
                header.biWidth = w;
                header.biHeight = h;
                header.biPlanes = 1;
                header.biBitCount = 32;
                payload.resize(sizeof(header) + w * h * 4);
                HDC dc = GetDC(nullptr);
                if (!dc) return false;
                int rows = GetDIBits(dc, medium.hBitmap, 0, h, payload.data() + sizeof(header), &info, DIB_RGB_COLORS);
                ReleaseDC(nullptr, dc);
                if (rows != static_cast<int>(h)) return false;
                memcpy(payload.data(), &header, sizeof(header));
                this->format = CF_DIB;
                return true;
            } else if (medium.hGlobal) {
                auto size = GlobalSize(medium.hGlobal);
                if (dropped && size > 32 * 1024 * 1024) continue;
                if (!ReadGlobal(format, medium.hGlobal, dropped)) continue;
                if (dropped && format != CF_HDROP) {
                    payload.resize(size);
                    auto* data = GlobalLock(medium.hGlobal);
                    if (!data) return false;
                    memcpy(payload.data(), data, size);
                    GlobalUnlock(medium.hGlobal);
                    if (format == CF_UNICODETEXT) {
                        auto length = wcsnlen(reinterpret_cast<const wchar_t*>(payload.data()), size / sizeof(wchar_t));
                        payload.resize((length + 1) * sizeof(wchar_t));
                        memset(payload.data() + length * sizeof(wchar_t), 0, sizeof(wchar_t));
                    }
                    this->format = format;
                }
                return true;
            }
        }
        return false;
    }
};

// BEGIN embedded setup
constexpr wchar_t kWizard[] = LR"wizard($pin = 'C908F45456B4077069076FFA5CD192F965AB65DFA264B837EAA1D9DA75DB27F2'
$bundleHash = 'EBF53E81A3566E7E026F6B1CA4DF45ECE1CAFB704330A12A028755EEF0B236B2'
# Release values are pinned by Release.ps1 in the generated Windhawk file.
$ErrorActionPreference = 'Stop'
$title = 'Dynamic Island – Island Bridge'
$root = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'WindhawkIsland'
$stage = Join-Path $root $runId
$source = 'https://github.com/bayonetta1993-cloud/dynamic-island-windhawk'
$url = $source + '/releases/download/v0.8.0/IslandBridge.zip'
$nl = [Environment]::NewLine
Add-Type -AssemblyName System.Windows.Forms
function Ask($text) {
    [Windows.Forms.MessageBox]::Show($text,$title,'YesNo','Question','Button2','DefaultDesktopOnly') -eq 'Yes'
}
function Info($text) {
    [void][Windows.Forms.MessageBox]::Show($text,$title,'OK','Information','Button1','DefaultDesktopOnly')
}
function Fingerprint($cert) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($cert.RawData)).Replace('-','') }
    finally { $sha.Dispose() }
}
function Find-Bridge {
    Get-AppxPackage -Name IslandNotificationBridge | Where-Object {
        $_.Publisher -eq 'CN=IslandNotificationBridge' -and $_.Status -eq 'Ok'
    } | Select-Object -First 1
}
function Get-Trusted {
    Get-ChildItem Cert:\LocalMachine\TrustedPeople | Where-Object { (Fingerprint $_) -eq $pin } | Select-Object -First 1
}
function Set-Trust($cert,[bool]$remove) {
    # Pass immutable DER data, never a user-writable file path, across elevation.
    if ((Fingerprint $cert) -ne $pin) { throw 'Falsches Zertifikat.' }
    $der = [Convert]::ToBase64String($cert.RawData)
    $op = if ($remove) { 'Remove' } else { 'Add' }
    $code = @'
$ErrorActionPreference='Stop'
$c=[Security.Cryptography.X509Certificates.X509Certificate2]::new([Convert]::FromBase64String('DERDATA'))
$s=[Security.Cryptography.X509Certificates.X509Store]::new('TrustedPeople','LocalMachine')
$s.Open('ReadWrite')
try { $s.OPERATION($c) } finally { $s.Close() }
'@
    $code = $code.Replace('DERDATA',$der).Replace('OPERATION',$op)
    $q = [string][char]34
    $argsLine = '-NoProfile -NonInteractive -Command ' + $q + $code + $q
    $p = Start-Process -FilePath (Join-Path $PSHOME 'powershell.exe') -ArgumentList $argsLine -Verb RunAs -Wait -PassThru
    if ($p.ExitCode -ne 0 -or ([bool](Get-Trusted) -eq $remove)) { throw 'Windows konnte das Zertifikat nicht ändern.' }
}
function Get-Bundle($path) {
    if (!(Ask ('Die Bridge verarbeitet Windows-Mitteilungen lokal. Für unser Projekt nutzen wir ein selbstsigniertes Zertifikat ohne externe Identitätsprüfung. Vor dem Vertrauen fragt Windows gesondert nach.' + $nl + $nl + 'Quellcode und Download auf GitHub' + $nl + $source + $nl + $nl + 'IslandBridge.zip herunterladen oder lokal auswählen?'))) { exit 2 }
    if (Ask 'Von GitHub herunterladen? Mit Nein kannst du die lokale ZIP-Datei auswählen.') {
        try {
            $ProgressPreference = 'SilentlyContinue'
            Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $path -TimeoutSec 120
        } catch { throw 'Download fehlgeschlagen. Prüfe den Release oder wähle beim nächsten Versuch die lokale ZIP-Datei.' }
    } else {
        $dialog = New-Object Windows.Forms.OpenFileDialog
        $dialog.Filter = 'Island Bridge (*.zip)|*.zip'
        if ($dialog.ShowDialog() -ne 'OK') { exit 2 }
        Copy-Item -LiteralPath $dialog.FileName -Destination $path
    }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $bundleHash) { throw 'Die ZIP-Prüfsumme passt nicht zu dieser Mod-Version. Installation abgebrochen.' }
}
function Install-Bridge {
    $zip = Join-Path $stage 'IslandBridge.zip'
    Get-Bundle $zip
    $dir = Join-Path $stage 'payload'
    Expand-Archive -LiteralPath $zip -DestinationPath $dir
    $file = Join-Path $dir 'IslandBridge.msix'
    $cert = [Security.Cryptography.X509Certificates.X509Certificate2]::new((Join-Path $dir 'IslandBridge.cer'))
    if ((Fingerprint $cert) -ne $pin -or $cert.Subject -ne 'CN=IslandNotificationBridge' -or
        $cert.HasPrivateKey -or $cert.NotAfter -le (Get-Date) -or $cert.NotBefore -gt (Get-Date)) { throw 'Zertifikat ungültig oder abgelaufen.' }
    $deps = @(Get-ChildItem -LiteralPath $dir -File -Filter '*.appx' | ForEach-Object {
        $signature = Get-AuthenticodeSignature -LiteralPath $_.FullName
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Microsoft Corporation(,|$)') { throw 'Ungültige Microsoft-Abhängigkeit.' }
        $_.FullName
    })
    $added = $false
    try {
        if (!(Get-Trusted)) {
            if (Ask 'Möchtest du das Zertifikat vor der Entscheidung anzeigen?') {
                [Security.Cryptography.X509Certificates.X509Certificate2UI]::DisplayCertificate($cert)
            }
            if (!(Ask ('Diesem Zertifikat auf dem ganzen Computer vertrauen? Windows kann auch andere damit signierte Pakete akzeptieren. Speicherort „Vertrauenswürdige Personen“.' + $nl + $nl + 'SHA-256' + $nl + $pin + $nl + $nl + 'Zertifikat hinzufügen und Bridge installieren?'))) { exit 2 }
            Set-Trust $cert $false
            $added = $true
        }
        $sig = Get-AuthenticodeSignature -LiteralPath $file
        if ($sig.Status -ne 'Valid' -or (Fingerprint $sig.SignerCertificate) -ne $pin) { throw 'Die MSIX-Signatur ist ungültig.' }
        $options = @{Path=$file}
        if ($deps.Count) { $options.DependencyPath = $deps }
        Add-AppxPackage @options
    } catch {
        if ($added -and (Ask 'Installation fehlgeschlagen. Das gerade hinzugefügte Zertifikat wieder entfernen?')) { Set-Trust $cert $true }
        throw
    }
}
try {
    $app = Find-Bridge
    if ($removeBridge) {
        if ($app -and (Ask 'Island Bridge und ihre lokalen App-Daten für dieses Windows-Konto löschen?')) {
            Remove-AppxPackage -Package $app.PackageFullName
        } elseif ($app) { exit 2 }
        $trusted = Get-Trusted
        if ($trusted -and (Ask ('Auch das Zertifikat für alle Windows-Konten entfernen? Andere Konten können betroffen sein.' + $nl + $pin))) { Set-Trust $trusted $true }
        exit 2
    }
    if (!$app -or [version]$app.Version -lt [version]'1.3.0.0') {
        if ($pin -notmatch '^[A-F0-9]{64}$' -or $bundleHash -notmatch '^[A-F0-9]{64}$') {
            throw 'Dieser Quellstand enthält noch keine Release-Prüfsummen. Bitte die Mod-Datei aus dem signierten Release verwenden.'
        }
        Install-Bridge
        $app = Find-Bridge
        if (!$app -or [version]$app.Version -lt [version]'1.3.0.0') { throw 'Windows hat die Bridge nicht registriert.' }
    }
    [IO.File]::WriteAllText((Join-Path $stage 'family.txt'),$app.PackageFamilyName,[Text.Encoding]::ASCII)
    exit 0
} catch {
    Info ($_.Exception.Message + $nl + 'Zum Wiederholen Aus speichern und erneut aktivieren.')
    exit 3
} finally {
    if (Test-Path -LiteralPath (Join-Path $stage 'payload')) { Remove-Item -LiteralPath (Join-Path $stage 'payload') -Recurse -Force -ErrorAction SilentlyContinue }
}
)wizard";
// END embedded setup

constexpr UINT_PTR kSetupTimer = 73;

class BridgeWizard {
    HANDLE process_{};
    fs::path stage_;
    void Cleanup() {
        if (process_) CloseHandle(process_);
        process_ = nullptr;
        if (!stage_.empty()) {
            std::error_code ec;
            for (auto file : {L"family.txt", L"IslandBridge.zip"})
                fs::remove(stage_ / file, ec);
            fs::remove(stage_, ec);
            stage_.clear();
        }
    }
    bool Launch(bool remove) {
        GUID guid{};
        wchar_t id[40]{}, system[MAX_PATH]{};
        PWSTR local{};
        if (FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, id, 40) ||
            !GetSystemDirectoryW(system, MAX_PATH) ||
            FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) return false;
        fs::path root = fs::path(local) / L"WindhawkIsland";
        CoTaskMemFree(local);
        fs::create_directories(root);
        if (!fs::create_directory(root / id)) return false;
        stage_ = root / id;
        auto exe = fs::path(system) / L"WindowsPowerShell\\v1.0\\powershell.exe";
        auto command = L"\"" + exe.native() + L"\" -NoLogo -NoProfile -NonInteractive -STA -Command \"$runId = '" +
                       id + L"'\n" + (remove ? L"$removeBridge = $true\n" : L"$removeBridge = $false\n") + kWizard + L"\"";
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, system, &si, &pi)) return false;
        CloseHandle(pi.hThread);
        process_ = pi.hProcess;
        return true;
    }
public:
    ~BridgeWizard() {
        // Never interrupt an installer or delete its input during an Explorer restart.
        if (process_) CloseHandle(process_);
    }
    void Begin(HWND window, bool remove) {
        if (process_) return;
        try {
            if (SetTimer(window, kSetupTimer, 500, nullptr) && Launch(remove)) return;
        } catch (...) {}
        KillTimer(window, kSetupTimer);
        Cleanup();
        MessageBoxW(nullptr, L"Die Einrichtung konnte nicht starten. Bitte prüfe, ob Windows PowerShell verfügbar ist und dein Benutzerordner beschreibbar ist.",
                    L"Dynamic Island", MB_ICONWARNING | MB_OK);
    }
    void Poll(HWND window, const Settings& settings) {
        if (!process_ || WaitForSingleObject(process_, 0) != WAIT_OBJECT_0) return;
        KillTimer(window, kSetupTimer);
        DWORD code = 1;
        GetExitCodeProcess(process_, &code);
        std::ifstream result(stage_ / L"family.txt");
        std::string family;
        std::getline(result, family);
        result.close();
        Cleanup();
        if (settings.notificationAccess != L"enabled" || code == 2 || code == 3) return;
        if (!code && family.starts_with("IslandNotificationBridge_") && family.size() < 80 &&
            family.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string::npos) {
            auto current = settings;
            current.bridge = fs::path(std::wstring(family.begin(), family.end())) / L"LocalState";
            if (StartBridge(current, true)) {
                SetEvent(shared.wake);
                return;
            }
        }
        MessageBoxW(nullptr, L"Die Bridge konnte nicht gestartet werden. Prüfe die Windows-Richtlinien und aktiviere den Benachrichtigungszugriff erneut über Aus und Aktivieren.",
                    L"Dynamic Island", MB_ICONWARNING | MB_OK);
    }
};

class Island {
    BridgeWizard wizard_;
    friend class IslandDropTarget;
    HWND window_{};
    HMONITOR monitor_{};
    Settings settings_{};
    Snapshot data_{};
    ClipboardPreview clip_;
    std::vector<ClipboardPreview> shelf_;
    size_t shelfPage_{}, mixerPage_{}, sliderSlot_{};
    std::wstring dragChannel_;
    int levelWheel_{};
    bool clipboardPending_{}, clipboardDirty_{true}, dropHover_{};
    int clipboardRetries_{};
    Surface surface_;
    GlassLayer glass_;
    bool sampling_{};
    bool blurActive_{};
    int regionWidth_{}, regionHeight_{}, regionRadius_{}, regionCrop_{};
    std::array<Artwork, PanelCount> art_;
    int current_{Home}, previous_{Home}, direction_{1}, queued_{-1}, queuedDirection_{};
    bool manual_{}, near_{}, wantOpen_{};
    ULONGLONG entered_{}, growAfter_{}, hideAfter_{}, musicAt_{}, statsAt_{}, minuteAt_{};
    std::array<double, 3> rings_{-1,-1,-1}, oldRings_{-1,-1,-1};
    float sizePhase_{}, contentPhase_{}, contentFrom_{};
    float scale_{1}, width_{}, open_{}, from_{}, target_{};
    ULONGLONG transition_{}, switchAt_{}, hoverAt_{}, collapseAt_{}, autoUntil_{};
    bool hovering_{}, suppressHover_{}, pressed_{}, dragging_{}, dragVolume_{};
    bool atEdge_{}, edgeBlocked_{}, visibleTarget_{};
    float visibility_{}, slideFrom_{}, progress_{}, progressFrom_{};
    ULONGLONG slideAt_{}, progressAt_{}, endUntil_{}, pulseAt_{};
    int crop_{};
    bool hotPrevious_{}, hotNext_{}, gesture_{}, gestureSwitched_{};
    UINT tickInterval_{};
    ULONGLONG nextSky_{};
    int wheel_{};
    float downX_{}, downY_{};

    void ConfigureBackdrop() {
        // Optional Windows compositor accent. Layered-window support varies by build.
        struct Accent { int state, flags; DWORD tint; int animation; };
        struct Attribute { int id; void* data; SIZE_T bytes; };
        using SetAttribute = BOOL(WINAPI*)(HWND, Attribute*);
        auto set = reinterpret_cast<SetAttribute>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
        if (!set) return;
        HIGHCONTRASTW contrast{sizeof(contrast)};
        SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0);
        const bool enabled = settings_.backdropBlur && !(contrast.dwFlags & HCF_HIGHCONTRASTON);
        Accent accent{enabled ? 3 : 0, 0, 0, 0};
        Attribute attribute{19, &accent, sizeof(accent)};
        blurActive_ = set(window_, &attribute) && enabled;
        if (!blurActive_ && regionWidth_) {
            SetWindowRgn(window_, nullptr, FALSE);
            regionWidth_ = 0;
        }
    }

    void ConfigureHotkeys() {
        const bool enable = settings_.keyboard && target_ > 0;
        SetHotkey(hotPrevious_, enable, kHotkeyPrevious, VK_LEFT);
        SetHotkey(hotNext_, enable, kHotkeyNext, VK_RIGHT);
    }

    void SetHotkey(bool& registered, bool enabled, int id, UINT key) {
        if (enabled == registered) return;
        if (enabled) {
            registered = RegisterHotKey(window_, id, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, key);
            if (!registered) Wh_Log(L"Overlay arrow shortcut unavailable (%lu)", GetLastError());
        } else {
            UnregisterHotKey(window_, id);
            registered = false;
        }
    }

    bool Moving() const {
        return transition_ || switchAt_ || slideAt_ || progressAt_ || pulseAt_ ||
               musicAt_ || statsAt_ || minuteAt_;
    }

    void Schedule() {
        const UINT interval = Moving() ? 16 : 60;
        if (interval != tickInterval_)
            tickInterval_ = SetTimer(window_, kFrameTimer, interval, nullptr) ? interval : 0;
    }

    void Reveal(bool show) {
        if (visibleTarget_ == show) return;
        slideFrom_ = visibility_;
        visibleTarget_ = show;
        slideAt_ = GetTickCount64();
        Schedule();
    }

    int Preferred() const {
        if (data_[Notifications].active) return Notifications;
        if (data_[Downloads].active || endUntil_) return Downloads;
        if (data_[Media].playing) return Media;
        return Home;
    }

    void MusicPulse() {
        if (settings_.duration && Preferred() == Media && (!musicAt_ || GetTickCount64() >= musicAt_ + 650)) {
            musicAt_ = GetTickCount64();
            Schedule();
        }
    }

    void CheckEdge(ULONGLONG now) {
        POINT cursor{};
        MONITORINFO info{sizeof(info)};
        if (!GetCursorPos(&cursor) || !GetMonitorInfoW(monitor_, &info)) return;
        const auto bounds = info.rcMonitor;
        int span = std::min<int>(bounds.right - bounds.left, std::lround(settings_.triggerWidth * scale_));
        int left = std::clamp<int>((info.rcWork.left + info.rcWork.right - span) / 2 +
            std::lround(settings_.x * scale_), bounds.left, bounds.right - span);
        RECT trigger{left, bounds.top, left + span,
                     bounds.top + std::lround(settings_.triggerHeight * scale_)};
        bool inside = PtInRect(&trigger, cursor);
        if (!inside) {
            entered_ = 0;
            edgeBlocked_ = false;
        } else if (!entered_) entered_ = now;
        bool hit = inside && !edgeBlocked_ && now - entered_ >= DWORD(settings_.hover);
        RECT rect{};
        bool close = false;
        if (visibleTarget_ && GetWindowRect(window_, &rect)) {
            int pad = std::lround(settings_.tolerance * scale_);
            InflateRect(&rect, pad, pad);
            close = PtInRect(&rect, cursor);
        }
        if (hit && !atEdge_) {
            MusicPulse();
        }
        if (hit || close || hovering_ || pressed_) collapseAt_ = 0;
        else if (atEdge_ || near_) collapseAt_ = now + settings_.hideDelay;
        atEdge_ = hit;
        near_ = close;
        if (!inside && !close && !hovering_) suppressHover_ = false;
    }

    void Animate(bool expand) {
        wantOpen_ = expand;
        Schedule();
    }

    void Resize(bool expand, ULONGLONG now) {
        float destination = expand ? 1.f : 0.f;
        if (target_ == destination) return;
        from_ = open_;
        contentFrom_ = contentPhase_;
        target_ = destination;
        transition_ = now;
        ConfigureHotkeys();
    }

    void SwitchTo(int panel, int direction) {
        if (switchAt_) {
            queued_ = panel == current_ ? -1 : panel;
            queuedDirection_ = direction;
            return;
        }
        if (panel == current_) return;
        if (panel == ClipboardPanel) clipboardRetries_ = 0;
        previous_ = current_;
        current_ = panel;
        direction_ = direction;
        switchAt_ = settings_.duration && open_ > .3f ? GetTickCount64() : 0;
        Schedule();
        Render();
    }

    void Cycle(int direction) {
        Animate(true);
        manual_ = true;
        const int base = queued_ >= 0 ? queued_ : current_;
        SwitchTo((base + direction + PanelCount) % PanelCount, direction);
    }

    static RectF Tab(float width, int panel) {
        // Reserve more space for the long clipboard label.
        constexpr float weights[]{55, 58, 57, 65, 89, 77, 135};
        static_assert(std::size(weights) == PanelCount);
        float start = 0;
        for (int i = 0; i < panel; ++i) start += weights[i];
        float ratio = (width - 24) / 536;
        return {12 + start * ratio, 148, weights[panel] * ratio - 2, 29};
    }

    void Button(Graphics& graphics, const RectF& rect, const wchar_t* text, BYTE alpha) {
        Rounded(graphics, rect, 8, Color(alpha / 5, 116, 129, 158));
        Label(graphics, text, rect, 13, true, alpha, true);
    }

    static RectF EntryBox(size_t slot) {
        return {16 + 249.f * (slot % 2), 13 + 40.f * (slot / 2), 242, 35};
    }

    static RectF Slider(size_t slot) {
        auto box = EntryBox(slot);
        return {box.X + 11, box.Y + 21, box.Width - 22, 14};
    }

    static size_t Pages(size_t count) { return std::max<size_t>(1, (count + 5) / 6); }

    void Pager(Graphics& g, size_t page, size_t count, BYTE alpha) {
        if (Pages(count) <= 1) return;
        Button(g, RectF(522, 49, 24, 24), L"‹", alpha);
        Label(g, std::to_wstring(page + 1), RectF(520, 74, 28, 20), 11, true, alpha, true);
        Button(g, RectF(522, 95, 24, 24), L"›", alpha);
    }

    void PaintMixer(Graphics& g, BYTE alpha) {
        const auto& rows = data_[Volume].channels;
        mixerPage_ = std::min(mixerPage_, Pages(rows.size()) - 1);
        for (size_t i = 0; i < 6 && mixerPage_ * 6 + i < rows.size(); ++i) {
            const auto& row = rows[mixerPage_ * 6 + i];
            const auto box = EntryBox(i);
            const auto bar = Slider(i);
            auto color = row.mic ? Color(alpha, 250, 155, 181) : Color(alpha, 104, 207, 255);
            Rounded(g, box, 11, Color(alpha / (row.master ? 9 : 16), 185, 202, 234));
            Rounded(g, RectF(box.X + 10, box.Y + 9, 6, 6), 3, color);
            Label(g, row.name, RectF(box.X + 21, box.Y + 1, 123, 20), 12, true, alpha);
            if (!row.master)
                Label(g, row.mic ? L"MIC" : L"OUT", RectF(box.X + 144, box.Y + 1, 32, 20),
                      10, true, alpha, true, true);
            Label(g, row.muted ? L"Stumm" : Percent(row.level * 100),
                  RectF(box.X + 178, box.Y + 1, 58, 20), 12, false, alpha, true);
            float length = std::clamp(row.level, 0.f, 1.f) * bar.Width;
            Rounded(g, RectF(bar.X, bar.Y + 3, bar.Width, 4), 2, Color(alpha / 5, 192, 209, 250));
            if (length > .2f) Rounded(g, RectF(bar.X, bar.Y + 3, length, 4), 2, color);
            Rounded(g, RectF(bar.X + length - 4, bar.Y + 1, 8, 8), 4, Color(alpha, 245, 249, 255));
        }
    }

    MixerRow* MixerAt(PointF point, bool wholeRow) {
        if (open_ < .95f || switchAt_ || current_ != Volume) return nullptr;
        auto& rows = data_[Volume].channels;
        for (size_t i = 0; i < 6 && mixerPage_ * 6 + i < rows.size(); ++i) {
            auto hit = wholeRow ? EntryBox(i) : Slider(i);
            if (!wholeRow) hit.Inflate(6, 2);
            if (hit.Contains(point)) {
                sliderSlot_ = i;
                return &rows[mixerPage_ * 6 + i];
            }
        }
        return nullptr;
    }

    void PaintSystem(Graphics& g, BYTE alpha) {
        const auto& data = data_[Performance];
        const wchar_t* labels[]{L"CPU", L"RAM", L"GPU", L"Netzwerk"};
        const Color colors[]{Color(alpha, 104, 202, 255), Color(alpha, 183, 155, 255),
                             Color(alpha, 94, 227, 183), Color(alpha, 255, 180, 95)};
        for (int i = 0; i < 4; ++i) {
            const float x = 14 + i * 124.f;
            Rounded(g, RectF(x, 12, 118, 120), 15, Color(alpha / 12, 175, 198, 239));
            Rounded(g, RectF(x + 11, 24, 6, 6), 3, colors[i]);
            Label(g, labels[i], RectF(x + 21, 16, 96, 22), 13, true, alpha);
            if (i < 3) {
                Label(g, Percent(rings_[i]), RectF(x + 9, 39, 101, 34), 23, true, alpha);
                Rounded(g, RectF(x + 12, 77, 94, 5), 3, Color(alpha / 5, 184, 197, 223));
                float amount = float(.94 * std::clamp(rings_[i], 0., 100.));
                if (amount > .1f) Rounded(g, RectF(x + 12, 77, amount, 5), 3, colors[i]);
            }
        }
        Label(g, data.cpuInfo, RectF(23, 91, 104, 23), 12, false, alpha, false, true);
        Label(g, data.ramInfo, RectF(147, 91, 104, 23), 12, false, alpha, false, true);
        std::wstring temp = data.gpuTemp < 0 ? L"– °C" : std::to_wstring(data.gpuTemp) + L" °C";
        Label(g, temp, RectF(335, 18, 45, 18), 11, true, alpha);
        Label(g, data.note, RectF(271, 86, 103, 20), 11, false, alpha, false, true);
        wchar_t memory[64] = L"VRAM –";
        if (data.vramUsed >= 0 && data.vramTotal > 0)
            swprintf_s(memory, L"%.1f/%.1f GiB", data.vramUsed, data.vramTotal);
        Label(g, memory, RectF(271, 105, 105, 20), 11, false, alpha, false, true);
        Label(g, data.title, RectF(395, 41, 106, 23), 13, true, alpha);
        Label(g, data.detail, RectF(395, 64, 106, 21), 12, false, alpha, false, true);
        float peak = std::max(.01f, *std::max_element(data.history.begin(), data.history.end()));
        std::array<PointF, 40> points;
        for (size_t i = 0; i < points.size(); ++i)
            points[i] = PointF(398 + 2.38f * i, 117 - 24 * data.history[i] / peak);
        Pen line(colors[3], 1.7f);
        line.SetLineJoin(LineJoinRound);
        g.DrawLines(&line, points.data(), static_cast<int>(points.size()));
    }

    void PaintAtmosphere(Graphics& g, float height) {
        const auto state = g.Save();
        GraphicsPath outline;
        Outline(outline, RectF(2, 2, width_ - 4, height - 4), 20 + 5 * open_);
        g.SetClip(&outline);
        const auto& home = data_[Home];
        bool motion = settings_.duration && settings_.weatherMotion && home.active;
        float phase = motion ? (GetTickCount64() % 60000) / 1000.f : 0;
        const Color accents[]{Color(91, 174, 255), Color(178, 105, 255), Color(60, 173, 255),
            Color(74, 226, 189), Color(96, 142, 255), Color(255, 139, 102), Color(141, 121, 255)};
        const auto& accent = accents[current_];
        auto bloom = [&](float x, float y, float w, float h, Color color) {
            GraphicsPath ellipse;
            ellipse.AddEllipse(x - w, y - h, 2 * w, 2 * h);
            PathGradientBrush light(&ellipse);
            light.SetCenterColor(color);
            Color transparent(0, color.GetR(), color.GetG(), color.GetB());
            INT count = 1;
            light.SetSurroundColors(&transparent, &count);
            g.FillPath(&light, &ellipse);
        };
        float drift = std::sin(phase * .314159f);
        bloom(width_ * (.78f + drift * .06f), -10, width_ * .56f, height * .92f,
              Color(70, accent.GetR(), accent.GetG(), accent.GetB()));
        bloom(width_ * .11f, height + 12, width_ * .58f, height * .72f,
              home.daylight ? Color(38, 63, 144, 221) : Color(37, 115, 77, 205));
        if (current_ == Home && home.active) {
            if (home.weatherCode < 2 && home.daylight)
                bloom(width_ * .72f, 35 + drift * 10, 176, 120, Color(176, 255, 188, 89));
            if (home.weatherCode > 0) {
                for (int i = 0; i < 5; ++i) {
                    float wave = std::sin(phase * .314159f + i);
                    bloom(width_ * (.13f + i * .20f + wave * .11f), 42 + i * 18.f,
                          152, 47, Color(55, 167, 193, 221));
                }
            }
        }
        g.Restore(state);
    }

    void PaintSky(Graphics& g, float height, float radius) {
        const auto& home = data_[Home];
        if (home.appId.empty() || width_ < 5 || height < 5) return;
        const bool day = home.active ? home.daylight : home.hour >= 7 && home.hour < 19;
        const bool dusk = home.hour == 6 || home.hour == 7 || home.hour == 18 || home.hour == 19;
        const bool precip = home.weatherCode >= 50;
        const bool snow = home.key == L"Schnee";
        Color left = day ? Color(165, 34, 89, 143) : Color(190, 15, 20, 54);
        Color right = day ? Color(135, 69, 149, 179) : Color(142, 71, 51, 115);
        if (dusk) right = Color(148, 183, 91, 73);
        if (precip || home.weatherCode > 1)
            right = day ? Color(160, 82, 105, 130) : Color(170, 42, 56, 83);
        auto saved = g.Save();
        GraphicsPath clip;
        Outline(clip, RectF(1.5f, 1.5f, width_ - 3, height - 3), radius);
        g.SetClip(&clip);
        LinearGradientBrush sky(PointF(0, height), PointF(width_, 0), left, right);
        g.FillRectangle(&sky, 0.f, 0.f, width_, height);
        if (open_ > .3f) {
            const float phase = settings_.duration && settings_.weatherMotion ?
                float(GetTickCount64() % 60000) / 1000 : 0;
            if (home.weatherCode > 0) {
                for (int i = 0; i < 3; ++i) {
                    const float x = 340 + i * 75.f + 36 * std::sin(phase * .314159f + i);
                    const float y = 44 + i * 30.f;
                    SolidBrush vapor(Color(25, 214, 230, 255));
                    g.FillEllipse(&vapor, x - 68, y, 147.f, 37.f);
                    g.FillEllipse(&vapor, x - 31, y - 25, 72.f, 63.f);
                }
            }
            if (precip || !day) {
                Pen rain(Color(114, 202, 228, 255), 1.f);
                SolidBrush dot(Color(149, 227, 242, 255));
                for (int i = 0; i < 42; ++i) {
                    float speed = !precip ? 0.f : snow ? .1f : .5f;
                    float y = height * std::fmod(i * .317f + speed * phase, 1.f);
                    float x = width_ * std::fmod(i * .618f + .06f, 1.f);
                    if (snow) x += 10 * std::sin(phase * 1.57f + i);
                    if (precip && !snow) {
                        x -= y * .13f;
                        g.DrawLine(&rain, x, y, x - 1.3f, y + 10);
                    } else {
                        float size = snow ? 3.f : 1.7f + .65f * std::sin(i + phase * 1.57f);
                        g.FillEllipse(&dot, x, y, size, size);
                    }
                }
            } else if (home.weatherCode < 2) {
                float drift = 11 * std::sin(phase * .314159f);
                for (int i = 0; i < 6; ++i) {
                    SolidBrush halo(Color(9, 255, 215, 136));
                    float r = 51 + i * 22.f;
                    g.FillEllipse(&halo, width_ * .7f + drift - r, -r, 2 * r, 2 * r);
                }
            }
        }
        g.Restore(saved);
    }

    void PaintHome(Graphics& g, BYTE alpha) {
        const auto& home = data_[Home];
        float t = minuteAt_ ? std::min(1.f, (GetTickCount64() - minuteAt_) / 450.f) : 1.f;
        Label(g, home.title, RectF(22, 12 + 8 * (1 - Ease(t)), 224, 76), 54, true, alpha);
        Label(g, home.detail, RectF(27, 86, 243, 26), 15, false, alpha, false, true);
        if (!home.active) {
            Label(g, home.appId.empty() ? L"Wetter deaktiviert" : home.appId,
                  RectF(268, 34, 242, 34), 17, true, alpha, true);
            Label(g, home.note, RectF(268, 70, 242, 24), 13, false, alpha, true, true);
            return;
        }

        float wave = settings_.duration && settings_.weatherMotion ? std::sin(GetTickCount64() / 900.f) : 0.f;
        if (home.key == L"Sonnig") {
            SolidBrush glow(Color(alpha, 255, 202, 97));
            g.FillEllipse(&glow, 296.f - wave, 36.f - wave, 24.f + wave * 2, 24.f + wave * 2);
            Pen ray(Color(alpha, 255, 213, 135), 2.f);
            for (int i = 0; i < 8; ++i) {
                float angle = i * .785398f + .12f * wave;
                float x = std::cos(angle), y = std::sin(angle);
                g.DrawLine(&ray, 308 + 17 * x, 48 + 17 * y, 308 + 22 * x, 48 + 22 * y);
            }
        } else if (home.key == L"Klar") {
            SolidBrush moon(Color(alpha, 238, 241, 252));
            Region crescent;
            GraphicsPath disc, mask;
            disc.AddEllipse(287.f, 27.f, 42.f, 42.f);
            mask.AddEllipse(301.f, 19.f, 39.f, 39.f);
            crescent.MakeEmpty();
            crescent.Union(&disc);
            crescent.Exclude(&mask);
            g.FillRegion(&moon, &crescent);
        } else {
            float x = 308 + 4 * wave;
            SolidBrush cloud(Color(alpha, 218, 231, 252));
            g.FillEllipse(&cloud, x - 22, 38.f, 23.f, 23.f);
            g.FillEllipse(&cloud, x - 12, 28.f, 32.f, 33.f);
            g.FillEllipse(&cloud, x + 7, 40.f, 22.f, 21.f);
            g.FillRectangle(&cloud, x - 12, 46.f, 28.f, 15.f);
            if (home.weatherCode >= 50) {
                Pen drops(Color(alpha, 129, 211, 255), 2.f);
                for (int i = -1; i <= 1; ++i)
                    g.DrawLine(&drops, x + i * 10, 65.f, x + i * 10 - 3, 71.f);
            }
        }
        Label(g, home.note, RectF(351, 17, 160, 43), 29, true, alpha);
        Label(g, home.key, RectF(353, 59, 157, 21), 14, false, alpha);
        Label(g, home.appId, RectF(282, 85, 228, 24), 13, false, alpha, false, true);
        Label(g, L"Open-Meteo", RectF(282, 110, 211, 18), 10, false, alpha, false, true);
    }

    void QueueClipboard() {
        if (clipboardDirty_ && !clipboardPending_ && clipboardRetries_ < 5 &&
            current_ == ClipboardPanel && open_ > .3f)
            clipboardPending_ = SetTimer(window_, kClipboardTimer, 45, nullptr) != 0;
    }

    void RefreshClipboard() {
        KillTimer(window_, kClipboardTimer);
        clipboardPending_ = false;
        if (!clipboardDirty_ || current_ != ClipboardPanel || open_ <= .3f) return;
        DWORD sequence = GetClipboardSequenceNumber();
        com_ptr<IDataObject> object;
        if (FAILED(OleGetClipboard(object.put()))) {
            if (++clipboardRetries_ < 5) QueueClipboard();
            return;
        }
        ClipboardPreview preview;
        if (object) preview.Read(object.get());
        if (!clipboardDirty_) return;
        if (sequence != GetClipboardSequenceNumber()) {
            if (++clipboardRetries_ < 5) QueueClipboard();
            return;
        }
        clipboardDirty_ = false;
        clip_ = std::move(preview);
        Render();
    }

    bool DragPreview(const POINTL* screen) {
        bool accept = false;
        if (screen) {
            POINT local{screen->x, screen->y};
            ScreenToClient(window_, &local);
            auto pt = Point(MAKELPARAM(local.x, local.y));
            accept = open_ > .8f && (Tab(width_, ClipboardPanel).Contains(pt) ||
                       (current_ == ClipboardPanel && RectF(10, 8, width_ - 54, 130).Contains(pt)));
            if (accept && current_ != ClipboardPanel && queued_ != ClipboardPanel) {
                manual_ = true;
                SwitchTo(ClipboardPanel, 1);
            }
        }
        if (dropHover_ != accept) {
            dropHover_ = accept;
            Render();
        }
        return accept;
    }

    size_t ShelfCount() const { return shelf_.size() + !clip_.heading.empty(); }

    void StoreDrop(ClipboardPreview entry) {
        if (entry.files.empty()) {
            shelf_.insert(shelf_.begin(), std::move(entry));
        } else {
            for (auto it = entry.files.rbegin(); it != entry.files.rend(); ++it) {
                ClipboardPreview file;
                file.heading = L"Datei";
                file.lines[0] = fs::path(*it).filename().wstring();
                file.format = CF_HDROP;
                const auto bytes = (it->size() + 1) * sizeof(wchar_t);
                DROPFILES header{};
                header.pFiles = sizeof(header);
                header.fWide = TRUE;
                file.payload.resize(sizeof(header) + bytes + sizeof(wchar_t));
                memcpy(file.payload.data(), &header, sizeof(header));
                memcpy(file.payload.data() + sizeof(header), it->c_str(), bytes);
                shelf_.insert(shelf_.begin(), std::move(file));
            }
        }
        size_t bytes = 0;
        for (size_t i = 0; i < shelf_.size(); ++i) {
            bytes += shelf_[i].payload.size();
            if (i == 18 || bytes > 64 * 1024 * 1024) {
                shelf_.resize(i);
                break;
            }
        }
        shelfPage_ = 0;
    }

    void ClickShelf(PointF point) {
        for (size_t slot = 0; slot < 6; ++slot) {
            const size_t index = shelfPage_ * 6 + slot;
            auto box = EntryBox(slot);
            if (index >= shelf_.size() || !box.Contains(point)) continue;
            if (point.X >= box.GetRight() - 28) {
                shelf_.erase(shelf_.begin() + index);
                Render();
                return;
            }
            // Only explicit clicks change the system clipboard. Files are copied, never moved.
            const auto& item = shelf_[index];
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, item.payload.size());
            if (!memory) return;
            auto* target = GlobalLock(memory);
            if (target) {
                memcpy(target, item.payload.data(), item.payload.size());
                GlobalUnlock(memory);
                if (OpenClipboard(window_)) {
                    if (EmptyClipboard() && SetClipboardData(item.format, memory)) memory = nullptr;
                    CloseClipboard();
                }
            }
            if (memory) GlobalFree(memory);
            return;
        }
    }

    void PaintClipboard(Graphics& g, BYTE alpha) {
        auto count = ShelfCount();
        shelfPage_ = std::min(shelfPage_, Pages(count) - 1);
        for (size_t i = 0; i < 6; ++i) {
            auto box = EntryBox(i);
            const size_t index = shelfPage_ * 6 + i;
            if (index >= count) {
                if (index == count) {
                    Rounded(g, box, 11, Color(alpha / 12, 144, 182, 255));
                    Label(g, L"+   Ablegen", box, 12, false, alpha, true, true);
                }
                break;
            }
            bool live = index == shelf_.size();
            const auto& item = live ? clip_ : shelf_[index];
            Rounded(g, box, 11, Color(alpha / 10, 178, 191, 224));
            RectF icon(box.X + 6, box.Y + 5, 25, 25);
            if (item.thumbnail) {
                float w = item.thumbnail->GetWidth(), h = item.thumbnail->GetHeight();
                float scale = 25 / std::max(w, h);
                g.DrawImage(item.thumbnail.get(), RectF(icon.X + (25 - w * scale) / 2,
                    icon.Y + (25 - h * scale) / 2, w * scale, h * scale));
            } else {
                Rounded(g, icon, 7, Color(alpha / 5, 114, 198, 250));
                Label(g, item.heading == L"Text" ? L"Aa" : L"▤", icon, 12, true, alpha, true);
            }
            Label(g, item.lines[0], RectF(box.X + 37, box.Y + 1, 175, 18), 12, true, alpha);
            Label(g, live ? L"Aktuell · " + item.heading : item.heading,
                  RectF(box.X + 37, box.Y + 17, 179, 16), 10, false, alpha, false, true);
            if (!live) Label(g, L"×", RectF(box.GetRight() - 28, box.Y, 28, 35), 16, false, alpha, true);
        }
        if (dropHover_) {
            Rounded(g, RectF(15, 11, 497, 119), 14, Color(BYTE(alpha * .91f), 23, 45, 70));
            Label(g, L"+   Ablegen", RectF(15, 11, 497, 119), 17, true, alpha, true);
        }
    }

    void PaintCard(Graphics& graphics, int index, float offset, BYTE alpha) {
        const auto& card = data_[index];
        if (!card.active && (index == Notifications || index == Media || index == Volume ||
            (index == Downloads && !endUntil_))) return;
        auto state = graphics.Save();
        const bool paged = index == Volume || index == ClipboardPanel;
        graphics.SetClip(RectF(9, 10, std::max(1.f, width_ - (paged ? 18 : 54)), 123));
        graphics.TranslateTransform(offset, 0);
        if (index == Performance || index == Home || index == ClipboardPanel || index == Volume) {
            if (index == ClipboardPanel) PaintClipboard(graphics, alpha);
            else if (index == Volume) PaintMixer(graphics, alpha);
            else if (index == Home) PaintHome(graphics, alpha);
            else PaintSystem(graphics, alpha);
            graphics.Restore(state);
            return;
        }
        const bool showArt = index == Media || index == Notifications;
        const float left = showArt ? 76.f : 19.f;
        const float textWidth = std::max(1.f, width_ - left - 49);
        if (showArt) {
            auto iconState = graphics.Save();
            if (index == Notifications && pulseAt_) {
                const float t = std::min(1.f, (GetTickCount64() - pulseAt_) / 420.f);
                const float zoom = 1.f + .10f * std::sin(3.141593f * t);
                graphics.TranslateTransform(40.5f * (1 - zoom), 38.5f * (1 - zoom));
                graphics.ScaleTransform(zoom, zoom);
            }
            Rounded(graphics, RectF(17, 15, 47, 47), 10, Color(alpha / 4, 115, 129, 160));
            if (auto* image = art_[index].Get(card.image)) {
                ImageAttributes attributes;
                ColorMatrix opacity{};
                for (int i = 0; i < 5; ++i) opacity.m[i][i] = 1;
                opacity.m[3][3] = alpha / 255.f;
                attributes.SetColorMatrix(&opacity);
                const auto sourceSize = static_cast<INT>(std::min(image->GetWidth(), image->GetHeight()));
                graphics.DrawImage(image, Rect(19, 17, 43, 43),
                                   (static_cast<INT>(image->GetWidth()) - sourceSize) / 2,
                                   (static_cast<INT>(image->GetHeight()) - sourceSize) / 2,
                                   sourceSize, sourceSize, UnitPixel, &attributes);
            } else {
                Label(graphics, index == Media ? L"♫" : L"●", RectF(17, 15, 47, 47),
                      19, true, alpha, true);
            }
            graphics.Restore(iconState);
        }
        Label(graphics, card.title, RectF(left, 15, textWidth, 25), 18, true, alpha);
        Label(graphics, card.detail, RectF(left, 41, textWidth, 21), 14, false, alpha, false, true);
        if (index == Media && card.active) {
            Button(graphics, RectF(76, 77, 54, 31), L"«", alpha);
            Button(graphics, RectF(137, 77, 93, 31), card.playing ? L"Pause" : L"Start", alpha);
            Button(graphics, RectF(237, 77, 54, 31), L"»", alpha);
            if (card.level >= 0) {
                Rounded(graphics, RectF(76, 118, 320, 4), 2, Color(alpha / 4, 195, 205, 240));
                if (card.level > .001) Rounded(graphics, RectF(76, 118, float(320 * card.level), 4),
                                               2, Color(alpha, 114, 215, 255));
            }
        } else if (index == Notifications && card.active) {
            if (!card.appId.empty()) Button(graphics, RectF(76, 77, 82, 31), L"Öffnen", alpha);
            Button(graphics, RectF(164, 77, 94, 31), L"Verwerfen", alpha);
            Label(graphics, card.note, RectF(265, 77, std::max(1.f, width_ - 309), 31),
                  12, false, alpha, false, true);
        } else {
            Label(graphics, card.note, RectF(left, 65, textWidth, 20), 13, false, alpha, false, true);
            if (index == Downloads && (card.active || (endUntil_ && card.level >= 0))) {
                const float track = width_ - 76;
                Rounded(graphics, RectF(19, 93, track, 6), 3, Color(alpha / 4, 115, 129, 160));
                const float length = card.level < 0 ? 44.f : track * progress_;
                if (length > .25f) Rounded(graphics, RectF(19, 93, length, 6), 3,
                    card.active ? Color(alpha, 92, 207, 255) : Color(alpha, 105, 239, 184));
            }
        }
        graphics.Restore(state);
    }

    void Render() {
        QueueClipboard();
        const bool mixer = current_ == Volume && visibility_ > 0 && open_ > .3f;
        if (shared.mixerVisible.exchange(mixer) != mixer) SetEvent(shared.wake);
        const bool reading = current_ == Performance && visibility_ > 0 && open_ > .3f;
        if (reading != sampling_) {
            sampling_ = reading;
            if (reading) SetEvent(shared.systemVisible);
            else ResetEvent(shared.systemVisible);
        }
        if (visibility_ <= 0) {
            if (IsWindowVisible(window_)) ShowWindow(window_, SW_HIDE);
            return;
        }
        MONITORINFO info{sizeof(info)};
        if (!GetMonitorInfoW(monitor_, &info)) {
            monitor_ = MonitorFromPoint(POINT{}, MONITOR_DEFAULTTOPRIMARY);
            if (!GetMonitorInfoW(monitor_, &info)) return;
        }
        const RECT area = info.rcWork;
        const int room = area.right - area.left;
        const int tall = area.bottom - area.top;
        if (room <= 0 || tall <= 0) return;
        const float fit = std::min({scale_, room / float(kWideWidth + 12),
                                   tall / float(kWideHeight + 6)});
        const int maxWidth = std::max(1, static_cast<int>(std::lround((kWideWidth + 12) * fit)));
        const int maxHeight = std::max(1, static_cast<int>(std::lround((kWideHeight + 6) * fit)));
        if (!surface_.Ensure(maxWidth, maxHeight)) return;
        width_ = kSmallWidth + (kWideWidth - kSmallWidth) * sizePhase_;
        const float height = kSmallHeight + (kWideHeight - kSmallHeight) * sizePhase_;
        const int w = std::clamp(static_cast<int>(std::lround(width_ * fit)), 1, room);
        const int h = std::clamp(static_cast<int>(std::lround(height * fit)), 1, tall);
        {
            bool painted = glass_.Paint(surface_.dc, w, h, 21 + 5 * open_, fit);
            if (painted) GdiFlush();
            Bitmap pixels(surface_.width, surface_.height, surface_.width * 4,
                          PixelFormat32bppPARGB, static_cast<BYTE*>(surface_.bits));
            Graphics graphics(&pixels);
            if (!painted) graphics.Clear(Color(0, 0, 0, 0));
            graphics.SetPageUnit(UnitPixel);
            graphics.ScaleTransform(fit, fit);
            graphics.SetSmoothingMode(SmoothingModeAntiAlias);
            graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            if (!painted) Glass(graphics, width_, height, 21 + 5 * open_);
            if (painted) {
                auto saved = graphics.Save();
                GraphicsPath outline;
                Outline(outline, RectF(1, 1, width_ - 2, height - 2), 21 + 5 * open_);
                graphics.SetClip(&outline);
                LinearGradientBrush highlight(PointF(0, 0), PointF(0, 18),
                                              Color(22, 185, 225, 255), Color(0, 185, 225, 255));
                graphics.FillRectangle(&highlight, 0.f, 0.f, width_, 18.f);
                LinearGradientBrush shade(PointF(0, height - 12), PointF(0, height),
                                          Color(0, 0, 0, 0), Color(64, 0, 0, 0));
                graphics.FillRectangle(&shade, 0.f, height - 12, width_, 12.f);
                graphics.Restore(saved);
            }
            PaintAtmosphere(graphics, height);
            if (current_ == Home) PaintSky(graphics, height, 21 + 5 * open_);
            if (open_ < .76f) {
                const auto alpha = static_cast<BYTE>(255 * (1 - Ease(open_ / .76f)));
                const Color accent = current_ == Notifications ? Color(alpha, 255, 155, 190)
                                   : Color(alpha, 106, 226, 242);
                Rounded(graphics, RectF(14, 15, 8, 8), 4, accent);
                std::wstring summary = kLabels[current_];
                if (current_ == Home) {
                    summary = data_[Home].title;
                    if (data_[Home].active) summary += L"    " + data_[Home].note;
                }
                if (current_ == Volume && data_[Volume].active) summary = data_[Volume].detail;
                if (current_ == Downloads && data_[Downloads].level >= 0)
                    summary = L"Download " + data_[Downloads].note;
                if (current_ == Downloads && endUntil_) summary = data_[Downloads].detail;
                if (current_ == Media && data_[Media].active) summary = data_[Media].title;
                bool music = current_ == Media && data_[Media].playing;
                if (music) {
                    if (auto* image = art_[Media].Get(data_[Media].image))
                        graphics.DrawImage(image, Rect(9, 9, 24, 24));
                    for (int i = 0; i < 4; ++i) {
                        float bar = 10.f + (settings_.duration ? 6.f * std::sin(GetTickCount64() / 155.f + i * 2) : 0.f);
                        Rounded(graphics, RectF(width_ - 34 + i * 5, 21 - bar / 2, 3, bar), 1.5f, accent);
                    }
                }
                Label(graphics, summary, RectF(37, 0, width_ - (music ? 78 : 48), 42), 14, true, alpha);
            }
            if (open_ > .3f) {
                const auto alpha = static_cast<BYTE>(255 * contentPhase_);
                const float page = switchAt_ ? Ease((GetTickCount64() - switchAt_) / 220.f) : 1.f;
                if (page < 1.f) PaintCard(graphics, previous_, -page * width_ * direction_,
                                         static_cast<BYTE>(alpha * (1 - page)));
                PaintCard(graphics, current_, (1 - page) * width_ * direction_,
                          static_cast<BYTE>(alpha * page));
                Rounded(graphics, RectF(width_ - 38, 13, 24, 24), 12, Color(alpha / 8, 193, 205, 233));
                Label(graphics, L"×", RectF(width_ - 38, 12, 24, 24), 15, false, alpha, true);
                Rounded(graphics, RectF(9, 144, width_ - 18, 37), 18, Color(alpha / 2, 1, 3, 9));
                for (int i = 0; i < PanelCount; ++i) {
                    const auto tab = Tab(width_, i);
                    if (i == current_) {
                        auto selected = tab;
                        selected.Width = std::lerp(Tab(width_, previous_).Width, tab.Width, page);
                        selected.X = std::lerp(Tab(width_, previous_).X, tab.X, page);
                        Rounded(graphics, selected, 14, Color(alpha / 5, 194, 215, 255));
                    }
                    if (i == Media && musicAt_) {
                        float t = std::min(1.f, (GetTickCount64() - musicAt_) / 650.f);
                        Rounded(graphics, tab, 10, Color(BYTE(alpha * .48f * std::sin(t * 3.1415926f)), 80, 188, 255));
                    }
                    Label(graphics, kLabels[i], tab, 12, i == current_, alpha, true, i != current_);
                }
            }
        }
        const int x = std::clamp(static_cast<int>(area.left + (room - w) / 2 +
                                      std::lround(settings_.x * fit)),
                                 static_cast<int>(area.left), static_cast<int>(area.right) - w);
        const int y = std::clamp(static_cast<int>(area.top + std::lround(settings_.y * fit)),
                                 static_cast<int>(area.top), static_cast<int>(area.bottom) - h);
        // Clip at the physical monitor edge even if another monitor sits above it.
        const int top = info.rcMonitor.top;
        const int distance = y - top + h;
        const int travel = static_cast<int>(std::lround(distance * visibility_));
        const int slideY = std::min<int>(area.bottom - h, top - h + travel);
        crop_ = std::clamp(top - slideY, 0, h - 1);
        POINT destination{x, slideY + crop_}, source{0, crop_};
        SIZE size{w, h - crop_};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(window_, nullptr, &destination, &size, surface_.dc, &source,
                                 0, &blend, ULW_ALPHA)) return;
        // Limit the compositor backdrop to the same silhouette as the alpha mask.
        int radius = std::lround((21 + 5 * open_) * fit);
        if (blurActive_ && (w != regionWidth_ || h != regionHeight_ ||
                            crop_ != regionCrop_ || radius != regionRadius_)) {
            auto region = CreateRoundRectRgn(0, -crop_, w + 1, h - crop_ + 1, radius * 2, radius * 2);
            if (region && SetWindowRgn(window_, region, FALSE)) {
                regionWidth_ = w;
                regionHeight_ = h;
                regionRadius_ = radius;
                regionCrop_ = crop_;
            } else if (region) DeleteObject(region);
        }
        if (!IsWindowVisible(window_)) ShowWindow(window_, SW_SHOWNOACTIVATE);
    }

    PointF Point(LPARAM position) const {
        RECT rect{};
        GetWindowRect(window_, &rect);
        const float fit = std::max(.01f, (rect.right - rect.left) / std::max(1.f, width_));
        return {GET_X_LPARAM(position) / fit, (GET_Y_LPARAM(position) + crop_) / fit};
    }

    void Queue(Action action, std::wstring key = {}, double level = 0) {
        {
            std::lock_guard guard(shared.lock);
            if (action == Action::VolumeLevel && !shared.commands.empty() &&
                shared.commands.back().action == action && shared.commands.back().key == key) {
                shared.commands.back().level = level;
            } else if (shared.commands.size() < 32) {
                shared.commands.push_back({action, std::move(key), level});
            }
        }
        SetEvent(shared.wake);
    }

    void SetVolume(float x) {
        auto bar = Slider(sliderSlot_);
        for (auto& row : data_[Volume].channels) {
            if (row.key != dragChannel_) continue;
            ChangeVolume(row, (x - bar.X) / bar.Width);
            break;
        }
    }

    void ChangeVolume(MixerRow& row, float value) {
        row.level = std::clamp(value, 0.f, 1.f);
        Queue(Action::VolumeLevel, row.key, row.level);
        Render();
    }

    void Click(PointF point) {
        const float x = point.X, y = point.Y;
        if (open_ < .8f) {
            collapseAt_ = 0;
            suppressHover_ = false;
            Animate(true);
            return;
        }
        if (RectF(width_ - 42, 8, 36, 38).Contains(point)) {
            Collapse();
            return;
        }
        for (int i = 0; i < PanelCount; ++i) {
            if (Tab(width_, i).Contains(point)) {
                manual_ = true;
                SwitchTo(i, i >= current_ ? 1 : -1);
                return;
            }
        }
        if (!switchAt_ && (current_ == Volume || current_ == ClipboardPanel)) {
            bool audio = current_ == Volume;
            size_t& page = audio ? mixerPage_ : shelfPage_;
            size_t pages = Pages(audio ? data_[Volume].channels.size() : ShelfCount());
            if (pages > 1 && x >= 519 && x <= 550) {
                if (y >= 48 && y <= 74) page = (page + pages - 1) % pages;
                if (y >= 94 && y <= 120) page = (page + 1) % pages;
                Render();
            } else if (!audio) ClickShelf(point);
            return;
        }
        const auto& card = data_[current_];
        if (!card.active || switchAt_) return;
        if (y < 77 || y > 108) return;
        if (current_ == Media) {
            manual_ = true;
            if (x >= 76 && x <= 130) Queue(Action::Previous, card.key);
            if (x >= 137 && x <= 230) Queue(Action::Toggle, card.key);
            if (x >= 237 && x <= 291) Queue(Action::Next, card.key);
        }
        if (current_ == Notifications) {
            if (x >= 76 && x <= 158 && !card.appId.empty()) NotificationModule::Open(card.appId);
            if (x >= 164 && x <= 258) Queue(Action::Dismiss, card.key);
        }
    }

    void Collapse() {
        if (endUntil_) data_[Downloads] = Card{};
        autoUntil_ = endUntil_ = hoverAt_ = collapseAt_ = 0;
        suppressHover_ = hovering_;
        edgeBlocked_ = entered_ != 0;
        manual_ = false;
        Animate(false);
    }

    void Tick() {
        const auto now = GetTickCount64();
        CheckEdge(now);
        if (hoverAt_ && now >= hoverAt_) {
            hoverAt_ = 0;
            if (hovering_ && !suppressHover_) Animate(true);
        }
        if (autoUntil_ && now >= autoUntil_) autoUntil_ = 0;
        if (endUntil_ && now >= endUntil_) {
            endUntil_ = 0;
            data_[Downloads] = Card{};
            Render();
        }
        if (now >= collapseAt_) collapseAt_ = 0;
        if (atEdge_ && !suppressHover_) wantOpen_ = true;
        const bool interacting = !suppressHover_ && (hovering_ || pressed_ || atEdge_ || near_ || collapseAt_);
        if (!interacting) {
            manual_ = false;
            wantOpen_ = false;
        }
        const int preferred = Preferred();
        if (!manual_ && !pressed_ && (queued_ >= 0 ? queued_ : current_) != preferred)
            SwitchTo(preferred, 1);
        const bool show = interacting || autoUntil_ || endUntil_ ||
                          (settings_.showMusic && data_[Media].playing) ||
                          data_[Notifications].active || data_[Downloads].active;
        const bool motion = settings_.duration > 0;
        if (show) {
            hideAfter_ = 0;
            if (!visibleTarget_) {
                Reveal(true);
                growAfter_ = now + (motion ? 200 : 0);
            }
        }
        const bool expand = show && (autoUntil_ || wantOpen_);
        Resize(expand && now >= growAfter_, now);
        if (!show && visibleTarget_ && !transition_ && open_ <= 0) {
            if (!hideAfter_) hideAfter_ = now + (motion ? 60 : 0);
            if (now >= hideAfter_) Reveal(false);
        }
        if (!Moving()) {
            const bool musicBars = current_ == Media && data_[Media].playing && !open_;
            const bool weatherMotion = settings_.weatherMotion && data_[Home].active && open_ == 1;
            if (visibleTarget_ && motion && (musicBars || (weatherMotion && now >= nextSky_))) {
                nextSky_ = now + (current_ == Home ? 55 : 240);
                Render();
            }
            Schedule();
            return;
        }
        auto elapsed = [&](ULONGLONG start, int duration = 0) {
            if (!motion) return 1.f;
            if (start >= now) return 0.f;
            return std::min(1.f, (now - start) / float(duration ? duration : settings_.duration));
        };
        if (transition_) {
            float t = elapsed(transition_, target_ ? settings_.duration : 200);
            open_ = std::lerp(from_, target_, Ease(t));
            sizePhase_ = open_;
            if (target_) sizePhase_ += .025f * std::sin(3.141593f * Ease((t - .62f) / .38f));
            contentPhase_ = target_ ? std::lerp(contentFrom_, 1.f, Ease((t - .25f) / .75f))
                                    : contentFrom_ * (1 - Ease(t * 2));
            if (t >= 1) {
                transition_ = 0;
                if (!target_ && !show) hideAfter_ = now + (motion ? 60 : 0);
            }
        }
        if (slideAt_) {
            float t = elapsed(slideAt_, visibleTarget_ ? 120 : 210);
            visibility_ = std::lerp(slideFrom_, visibleTarget_ ? 1.f : 0.f, Ease(t));
            if (t >= 1) slideAt_ = 0;
        }
        if (progressAt_) {
            float t = elapsed(progressAt_);
            progress_ = progressFrom_ + (float(data_[Downloads].level) - progressFrom_) * Ease(t);
            if (t >= 1) progressAt_ = 0;
        }
        if (pulseAt_ && now >= pulseAt_ + 420) pulseAt_ = 0;
        if (switchAt_ && now >= switchAt_ + 220) {
            switchAt_ = 0;
            if (queued_ >= 0) SwitchTo(std::exchange(queued_, -1), queuedDirection_);
        }
        if (musicAt_ && now >= musicAt_ + 650) musicAt_ = 0;
        if (minuteAt_ && now >= minuteAt_ + 450) minuteAt_ = 0;
        if (statsAt_) {
            float t = Ease(elapsed(statsAt_));
            for (int i = 0; i < 3; ++i) {
                double next = data_[Performance].usage[i];
                rings_[i] = oldRings_[i] < 0 || next < 0 ? next : std::lerp(oldRings_[i], next, t);
            }
            if (t >= 1) statsAt_ = 0;
        }
        Render();
        Schedule();
    }

public:
    void Attach(HWND window) { window_ = window; }

    void Configure() {
        const auto oldAccess = settings_.notificationAccess;
        {
            std::lock_guard guard(shared.lock);
            settings_ = shared.settings;
        }
        if (!oldAccess.empty() && oldAccess != settings_.notificationAccess) {
            if (settings_.notificationAccess == L"enabled" || settings_.notificationAccess == L"remove") {
                wizard_.Begin(window_, settings_.notificationAccess == L"remove");
            }
            if (settings_.notificationAccess == L"manage")
                ShellExecuteW(nullptr, L"open", L"ms-settings:privacy-notifications", nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (settings_.notificationAccess != L"enabled") data_[Notifications] = {};
        POINT cursor{};
        GetCursorPos(&cursor);
        // The primary monitor contains the virtual desktop origin.
        monitor_ = MonitorFromPoint(settings_.cursorMonitor ? cursor : POINT{},
                                    MONITOR_DEFAULTTOPRIMARY);
        UINT x = 96, y = 96;
        if (SUCCEEDED(GetDpiForMonitor(monitor_, MDT_EFFECTIVE_DPI, &x, &y))) scale_ = x / 96.f;
        BOOL animations = TRUE;
        if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations)
            settings_.duration = 0;
        ConfigureBackdrop();
        ConfigureHotkeys();
        Schedule();
        Render();
    }

    void Update() {
        Snapshot data;
        {
            std::lock_guard guard(shared.lock);
            data = shared.data;
        }
        const auto now = GetTickCount64();
        if (settings_.notificationAccess != L"enabled") data[Notifications] = {};
        auto& download = data[Downloads];
        const auto& old = data_[Downloads];
        const bool started = download.active && (!old.active || old.key != download.key);
        const bool ended = old.active && !download.active && !download.key.empty();
        const bool notice = data[Notifications].active &&
            data[Notifications].key != data_[Notifications].key;
        if (notice && settings_.duration) pulseAt_ = now;
        if (started) endUntil_ = 0;
        if (ended) endUntil_ = now + settings_.dwell;
        if (notice && current_ == Media) musicAt_ = 0;
        if (!download.active && !endUntil_)
            download = Card{};
        if (started || download.level != old.level) {
            progressFrom_ = started ? 0 : progress_;
            progressAt_ = download.level >= 0 ? now : 0;
        }
        if (data[Performance].usage != data_[Performance].usage) {
            oldRings_ = rings_;
            if (current_ == Performance && open_ > .5f && settings_.duration) statsAt_ = now;
            else rings_ = data[Performance].usage;
        }
        if (current_ == Home && visibleTarget_ && settings_.duration &&
            data[Home].title != data_[Home].title) minuteAt_ = now;
        const bool changed = data[current_] != data_[current_];
        data_ = std::move(data);
        if ((notice || started || ended) && !manual_ && !pressed_ && settings_.autoExpand)
            autoUntil_ = now + settings_.dwell;
        if (!data_[Notifications].active && !data_[Downloads].active && !endUntil_)
            autoUntil_ = 0;
        if (changed) Render();
        Tick();
    }

    LRESULT Message(UINT message, WPARAM w, LPARAM l) {
        switch (message) {
            case kData: Update(); return 0;
            case kSettings: Configure(); return 0;
            case WM_SETTINGCHANGE:
            case WM_DISPLAYCHANGE: Configure(); return 0;
            case WM_DPICHANGED:
                scale_ = HIWORD(w) / 96.f;
                Render();
                return 0;
            case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
            case WM_ERASEBKGND: return 1;
            case WM_CLIPBOARDUPDATE:
                clip_ = {};
                clipboardDirty_ = true;
                clipboardRetries_ = 0;
                if (current_ == ClipboardPanel) Render();
                return 0;
            case WM_TIMER:
                if (w == kSetupTimer) wizard_.Poll(window_, settings_);
                if (w == kClipboardTimer) RefreshClipboard();
                if (w == kFrameTimer) Tick();
                return 0;
            case WM_MOUSEMOVE: {
                if (!visibleTarget_) return 0;
                if (!hovering_) {
                    TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, window_, 0};
                    TrackMouseEvent(&tracking);
                    hovering_ = true;
                    MusicPulse();
                    collapseAt_ = 0;
                    if (!suppressHover_) {
                        hoverAt_ = GetTickCount64() + settings_.hover;
                        Schedule();
                    }
                }
                if (dragVolume_) {
                    SetVolume(Point(l).X);
                } else if (pressed_ && !dragging_) {
                    auto point = Point(l);
                    if (std::abs(point.X - downX_) >= 35 && std::abs(point.Y - downY_) < 24) {
                        dragging_ = true;
                        Cycle(point.X < downX_ ? 1 : -1);
                    }
                }
                return 0;
            }
            case WM_MOUSELEAVE:
                hovering_ = false;
                hoverAt_ = 0;
                if (visibleTarget_) collapseAt_ = GetTickCount64() + settings_.hideDelay;
                Schedule();
                return 0;
            case WM_LBUTTONDOWN: {
                MusicPulse();
                auto point = Point(l);
                downX_ = point.X;
                downY_ = point.Y;
                pressed_ = true;
                dragging_ = false;
                auto* slider = MixerAt(point, false);
                dragVolume_ = slider != nullptr;
                if (slider) dragChannel_ = slider->key;
                SetCapture(window_);
                if (dragVolume_) SetVolume(point.X);
                return 0;
            }
            case WM_LBUTTONUP: {
                const bool click = pressed_ && !dragging_ && !dragVolume_;
                if (dragVolume_) SetVolume(Point(l).X);
                pressed_ = dragVolume_ = false;
                if (GetCapture() == window_) ReleaseCapture();
                if (click) Click(Point(l));
                return 0;
            }
            case WM_CAPTURECHANGED: pressed_ = dragVolume_ = false; return 0;
            case WM_RBUTTONUP: Collapse(); return 0;
            case WM_MOUSEWHEEL:
            case WM_MOUSEHWHEEL: {
                if (dragVolume_) return 0;
                if (message == WM_MOUSEWHEEL) {
                    POINT local{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
                    ScreenToClient(window_, &local);
                    if (auto* row = MixerAt(Point(MAKELPARAM(local.x, local.y)), true)) {
                        if (row->key != dragChannel_) levelWheel_ = 0;
                        dragChannel_ = row->key;
                        levelWheel_ += GET_WHEEL_DELTA_WPARAM(w);
                        int steps = levelWheel_ / WHEEL_DELTA;
                        levelWheel_ %= WHEEL_DELTA;
                        if (steps) ChangeVolume(*row, row->level + steps * .02f);
                        return 0;
                    }
                }
                wheel_ += GET_WHEEL_DELTA_WPARAM(w);
                while (std::abs(wheel_) >= WHEEL_DELTA) {
                    const int sign = wheel_ > 0 ? 1 : -1;
                    wheel_ -= sign * WHEEL_DELTA;
                    Cycle(message == WM_MOUSEHWHEEL ? sign : -sign);
                }
                return 0;
            }
            case WM_GESTURE: {
                GESTUREINFO gi{sizeof(gi)};
                auto handle = reinterpret_cast<HGESTUREINFO>(l);
                if (!GetGestureInfo(handle, &gi) || gi.dwID != GID_PAN) break;
                if ((gi.dwFlags & GF_BEGIN) || !gesture_) {
                    gesture_ = true;
                    gestureSwitched_ = false;
                    downX_ = gi.ptsLocation.x;
                }
                const float dx = gi.ptsLocation.x - downX_;
                if (!gestureSwitched_ && std::abs(dx) >= 38 * scale_) {
                    Cycle(dx < 0 ? 1 : -1);
                    gestureSwitched_ = true;
                }
                if (gi.dwFlags & GF_END) gesture_ = false;
                CloseGestureInfoHandle(handle);
                return 0;
            }
            case WM_HOTKEY:
                if (w == kHotkeyPrevious || w == kHotkeyNext) Cycle(w == kHotkeyNext ? 1 : -1);
                return 0;
            case WM_DESTROY:
                SetHotkey(hotPrevious_, false, kHotkeyPrevious, VK_LEFT);
                SetHotkey(hotNext_, false, kHotkeyNext, VK_RIGHT);
                KillTimer(window_, kFrameTimer);
                return 0;
        }
        return DefWindowProcW(window_, message, w, l);
    }
};

class IslandDropTarget final : public IDropTarget {
    LONG refs_{1};
    Island& island_;
    bool supported_{};
public:
    explicit IslandDropTarget(Island& island) : island_(island) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_IDropTarget) return E_NOINTERFACE;
        *out = static_cast<IDropTarget*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG refs = InterlockedDecrement(&refs_);
        if (!refs) delete this;
        return refs;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* source, DWORD keys, POINTL pt, DWORD* effect) override {
        supported_ = source && ClipboardPreview{}.Read(source, true);
        return DragOver(keys, pt, effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL pt, DWORD* effect) override {
        bool copy = supported_ && (*effect & DROPEFFECT_COPY);
        *effect = DROPEFFECT_NONE;
        try {
            if (island_.DragPreview(copy ? &pt : nullptr)) *effect = DROPEFFECT_COPY;
            return S_OK;
        } catch (...) {
            return E_FAIL;
        }
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        supported_ = false;
        try {
            island_.DragPreview(nullptr);
            return S_OK;
        } catch (...) {
            return E_FAIL;
        }
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* source, DWORD keys, POINTL pt, DWORD* effect) override {
        DragOver(keys, pt, effect);
        if (*effect) {
            *effect = DROPEFFECT_NONE;
            try {
                ClipboardPreview dropped;
                if (source && dropped.Read(source, false, true)) {
                    island_.StoreDrop(std::move(dropped));
                    island_.manual_ = true;
                    island_.SwitchTo(ClipboardPanel, 1);
                    island_.Render();
                    *effect = DROPEFFECT_COPY;
                }
            } catch (...) {
                Wh_Log(L"Unable to create drop preview");
            }
        }
        return DragLeave();
    }
};


LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    auto* island = reinterpret_cast<Island*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        island = static_cast<Island*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(island));
        island->Attach(hwnd);
    }
    if (island) {
        try {
            return island->Message(message, w, l);
        } catch (...) {
            Wh_Log(L"Overlay window message failed (%u)", message);
        }
    }
    return DefWindowProcW(hwnd, message, w, l);
}

DWORD WINAPI UiThread(void*) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto apartment = OleInitialize(nullptr);
    GdiplusStartupInput input;
    ULONG_PTR gdiplus = 0;
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<PCWSTR>(&WindowProc), &module);
    if (module && GdiplusStartup(&gdiplus, &input, nullptr) == Ok) {
        WNDCLASSW cls{};
        cls.lpfnWndProc = WindowProc;
        cls.hInstance = module;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.lpszClassName = kClass;
        if (RegisterClassW(&cls)) {
            Island island;
            auto hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
                                            WS_EX_NOACTIVATE,
                                        kClass, L"Dynamic Island", WS_POPUP,
                                        0, 0, 1, 1, nullptr, nullptr, module, &island);
            if (hwnd) {
                bool listening = AddClipboardFormatListener(hwnd);
                if (!listening) Wh_Log(L"Clipboard listener unavailable (%lu)", GetLastError());
                bool registered = false;
                if (SUCCEEDED(apartment)) {
                    auto* drop = new (std::nothrow) IslandDropTarget(island);
                    if (drop) {
                        registered = SUCCEEDED(RegisterDragDrop(hwnd, drop));
                        drop->Release();
                    }
                }
                if (!registered) Wh_Log(L"OLE drop target unavailable");
                GESTURECONFIG gesture{GID_PAN, GC_PAN | GC_PAN_WITH_SINGLE_FINGER_HORIZONTALLY,
                                      GC_PAN_WITH_SINGLE_FINGER_VERTICALLY | GC_PAN_WITH_INERTIA};
                SetGestureConfig(hwnd, 0, 1, &gesture, sizeof(gesture));
                SendMessageW(hwnd, kSettings, 0, 0);

                HANDLE workerThread = CreateThread(nullptr, 0, Worker, hwnd, 0, nullptr);
                {
                    std::lock_guard guard(shared.lock);
                    shared.window = hwnd;
                }
                if (workerThread) {
                    HANDLE systemThread = CreateThread(nullptr, 0, SystemBridge, nullptr, 0, nullptr);
                    if (!systemThread) Wh_Log(L"System bridge startup failed (%lu)", GetLastError());
                    HANDLE weatherThread = CreateThread(nullptr, 0, WeatherWorker, nullptr, 0, nullptr);
                    for (;;) {
                        const DWORD result = MsgWaitForMultipleObjectsEx(
                            1, &shared.stop, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                        if (result != WAIT_OBJECT_0 + 1) break;
                        MSG message;
                        while (WaitForSingleObject(shared.stop, 0) != WAIT_OBJECT_0 &&
                               PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                            if (message.message == WM_QUIT) {
                                SetEvent(shared.stop);
                                break;
                            }
                            TranslateMessage(&message);
                            DispatchMessageW(&message);
                        }
                    }
                    SetEvent(shared.stop);
                    ShowWindow(hwnd, SW_HIDE);
                    WaitForSingleObject(workerThread, INFINITE);
                    CloseHandle(workerThread);
                    if (systemThread) {
                        WaitForSingleObject(systemThread, INFINITE);
                        CloseHandle(systemThread);
                    }
                    if (weatherThread) {
                        WaitForSingleObject(weatherThread, INFINITE);
                        CloseHandle(weatherThread);
                    }
                } else {
                    Wh_Log(L"Unable to start the overlay data worker");
                }
                {
                    std::lock_guard guard(shared.lock);
                    shared.window = nullptr;
                }
                if (registered) RevokeDragDrop(hwnd);
                if (listening) RemoveClipboardFormatListener(hwnd);
                KillTimer(hwnd, kClipboardTimer);
                DestroyWindow(hwnd);
            }
            UnregisterClassW(kClass, module);
        }
        GdiplusShutdown(gdiplus);
    }
    if (SUCCEEDED(apartment)) OleUninitialize();
    return 0;
}

HANDLE singleton{};

void Shutdown() {
    if (shared.stop) SetEvent(shared.stop);
    if (shared.uiThread) {
        WaitForSingleObject(shared.uiThread, INFINITE);
        CloseHandle(shared.uiThread);
        shared.uiThread = nullptr;
    }
    for (HANDLE* handle : {&shared.stop, &shared.wake, &shared.weatherWake, &shared.systemVisible, &singleton}) {
        if (*handle) {
            CloseHandle(*handle);
            *handle = nullptr;
        }
    }
}

}  // namespace

// Windhawk entry points. The overlay uses documented APIs and no shell hooks. --
BOOL Wh_ModInit() {
    DWORD shellProcess{};
    if (auto shell = GetShellWindow()) GetWindowThreadProcessId(shell, &shellProcess);
    if (shellProcess && shellProcess != GetCurrentProcessId()) return FALSE;
    singleton = CreateMutexW(nullptr, FALSE, L"Local\\Windhawk.DynamicIslandOverlay");
    if (!singleton || GetLastError() == ERROR_ALREADY_EXISTS) {
        Shutdown();
        return FALSE;
    }
    try {
        shared.settings = LoadSettings();
    } catch (...) {
        Wh_Log(L"Unable to read overlay settings");
        Shutdown();
        return FALSE;
    }
    shared.stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    shared.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    shared.weatherWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    shared.systemVisible = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!shared.stop || !shared.wake || !shared.weatherWake || !shared.systemVisible) {
        Shutdown();
        return FALSE;
    }
    return TRUE;
}

void Wh_ModAfterInit() {
    shared.uiThread = CreateThread(nullptr, 0, UiThread, nullptr, 0, nullptr);
    if (!shared.uiThread) Wh_Log(L"Unable to start the overlay UI thread");
}

void Wh_ModSettingsChanged() {
    try {
        auto updated = LoadSettings();
        std::lock_guard guard(shared.lock);
        if (updated.location != shared.settings.location) {
            shared.weather = {};
            SetEvent(shared.weatherWake);
        }
        shared.settings = std::move(updated);
        if (shared.window) PostMessageW(shared.window, kSettings, 0, 0);
        if (shared.wake) SetEvent(shared.wake);
    } catch (...) {
        Wh_Log(L"Unable to update overlay settings");
    }
}

void Wh_ModUninit() { Shutdown(); }
