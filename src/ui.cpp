#include "ui.hpp"

#include "macro.hpp"

#include <Geode/Geode.hpp>
#include <imgui-cocos.hpp>
#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

using namespace geode::prelude;

namespace luma::ui {

namespace {

namespace fs = std::filesystem;

bool g_open = false;
std::vector<std::string> g_macroFiles;
std::string g_selectedMacro = "last";
char g_macroName[80] = "my-macro";
std::string g_overwriteName;

void notice(std::string const& text, NotificationIcon icon = NotificationIcon::Info) {
    Notification::create(text, icon)->show();
}

fs::path macrosDirectory() {
    return macroPath().parent_path();
}

fs::path namedMacroPath(std::string const& name) {
    return macrosDirectory() / (name + ".luma");
}

void refreshMacroFiles() {
    g_macroFiles.clear();
    auto const dir = macrosDirectory();
    std::error_code ec;

    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fileEc;
        if (!it->is_regular_file(fileEc) || fileEc)
            continue;
        if (it->path().extension() == ".luma")
            g_macroFiles.push_back(it->path().stem().string());
    }

    std::sort(g_macroFiles.begin(), g_macroFiles.end());

    if (std::find(g_macroFiles.begin(), g_macroFiles.end(), g_selectedMacro) == g_macroFiles.end()) {
        auto last = std::find(g_macroFiles.begin(), g_macroFiles.end(), "last");
        if (last != g_macroFiles.end())
            g_selectedMacro = "last";
        else
            g_selectedMacro = g_macroFiles.empty() ? std::string() : g_macroFiles.front();
    }
}

void setMacroName(std::string const& name) {
    std::snprintf(g_macroName, sizeof(g_macroName), "%s", name.c_str());
}

bool cleanMacroName(std::string& name) {
    auto first = name.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return false;
    auto last = name.find_last_not_of(" \t\r\n");
    name = name.substr(first, last - first + 1);

    if (name.size() >= 5 && name.compare(name.size() - 5, 5, ".luma") == 0)
        name.resize(name.size() - 5);
    if (name.empty() || name == "." || name == ".." || name.back() == '.' || name.back() == ' ')
        return false;

    for (unsigned char ch : name) {
        bool const allowed =
            (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == ' ';
        if (!allowed)
            return false;
    }

    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    if (upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL" ||
        upper == "COM1" || upper == "COM2" || upper == "COM3" || upper == "COM4" ||
        upper == "COM5" || upper == "COM6" || upper == "COM7" || upper == "COM8" ||
        upper == "COM9" || upper == "LPT1" || upper == "LPT2" || upper == "LPT3" ||
        upper == "LPT4" || upper == "LPT5" || upper == "LPT6" || upper == "LPT7" ||
        upper == "LPT8" || upper == "LPT9")
        return false;

    return true;
}

void saveNamedMacro(std::string const& name) {
    auto& engine = Engine::get();
    if (engine.macro().empty()) {
        notice("Luma: there is no macro to save", NotificationIcon::Warning);
        return;
    }

    auto result = engine.macro().save(namedMacroPath(name));
    if (result.isOk()) {
        g_selectedMacro = name;
        setMacroName(name);
        refreshMacroFiles();
        notice("Luma: saved " + name + ".luma", NotificationIcon::Success);
    } else {
        notice("Luma: " + result.unwrapErr(), NotificationIcon::Error);
    }
}

void requestSaveNamedMacro() {
    std::string name = g_macroName;
    if (!cleanMacroName(name)) {
        notice("Luma: use letters, numbers, spaces, _ or - for the name", NotificationIcon::Warning);
        return;
    }

    std::error_code ec;
    bool const exists = fs::exists(namedMacroPath(name), ec);
    if (ec) {
        notice("Luma: couldn't check the target file", NotificationIcon::Error);
        return;
    }

    if (exists) {
        g_overwriteName = name;
        ImGui::OpenPopup("Overwrite macro?");
        return;
    }

    saveNamedMacro(name);
}

void loadNamedMacro(std::string const& name) {
    auto result = Macro::load(namedMacroPath(name));
    if (!result.isOk()) {
        notice("Luma: " + result.unwrapErr(), NotificationIcon::Error);
        return;
    }

    auto& engine = Engine::get();
    engine.stop();
    engine.macro() = std::move(result).unwrap();
    g_selectedMacro = name;
    setMacroName(name);
    notice("Luma: loaded " + name + ".luma", NotificationIcon::Success);
}

const char* stateLabel(Engine const& engine) {
    switch (engine.state()) {
        case State::Recording: return "RECORDING";
        case State::Playing:
            return engine.playbackWaiting() ? "PLAY · WAITING FOR RETRY" : "PLAYING";
        default: return "IDLE";
    }
}

ImVec4 stateColor(Engine const& engine) {
    switch (engine.state()) {
        case State::Recording: return ImVec4(1.00f, 0.34f, 0.31f, 1.00f);
        case State::Playing: return ImVec4(0.35f, 0.86f, 0.68f, 1.00f);
        default: return ImVec4(0.65f, 0.70f, 0.78f, 1.00f);
    }
}

void drawWindow() {
    if (!g_open)
        return;

    refreshMacroFiles();

    auto& engine = Engine::get();
    ImGui::SetNextWindowSize(ImVec2(455.0f, 560.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.98f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(15.0f, 14.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.065f, 0.085f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.20f, 0.38f, 0.48f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.13f, 0.19f, 0.25f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.19f, 0.31f, 0.40f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.42f, 0.50f, 1.00f));

    if (ImGui::Begin("Luma Macro", &g_open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextDisabled("GEOMETRY DASH 2.2081  /  GEODE 5.10.1");
        ImGui::Separator();

        ImGui::TextUnformatted("STATUS");
        ImGui::SameLine(92.0f);
        ImGui::TextColored(stateColor(engine), "%s", stateLabel(engine));

        ImGui::Text("Events: %zu", engine.macro().events().size());
        if (engine.state() == State::Playing && !engine.macro().empty()) {
            float const progress = static_cast<float>(engine.playbackIndex()) /
                                   static_cast<float>(engine.macro().events().size());
            ImGui::ProgressBar(progress, ImVec2(-1.0f, 7.0f), "");
        }

        if (engine.playbackWaiting()) {
            ImGui::TextWrapped("The macro reached its last input. Playback stays enabled and starts again after the next level reset.");
        } else if (engine.state() == State::Playing) {
            ImGui::TextWrapped("Playback is armed. It will keep running until you disable it.");
        } else if (engine.state() == State::Recording) {
            ImGui::TextWrapped("Recording from the start of the current attempt.");
        } else {
            ImGui::TextWrapped("Record a run, then enable playback to repeat it on each attempt.");
        }

        ImGui::Spacing();
        ImGui::Separator();

        float const gap = ImGui::GetStyle().ItemSpacing.x;
        float const buttonWidth = (ImGui::GetContentRegionAvail().x - gap) * 0.5f;
        ImVec2 const buttonSize(buttonWidth, 34.0f);

        if (engine.state() == State::Recording) {
            if (ImGui::Button("Save recording", buttonSize)) {
                auto result = engine.finishRecording();
                notice(result.isOk() ? "Luma: macro saved to last.luma" : "Luma: nothing to save",
                       result.isOk() ? NotificationIcon::Success : NotificationIcon::Warning);
                refreshMacroFiles();
            }
        } else {
            ImGui::BeginDisabled(engine.state() == State::Playing || !PlayLayer::get());
            if (ImGui::Button("Record from start", buttonSize)) {
                if (engine.beginRecording())
                    notice("Luma: recording started", NotificationIcon::Success);
            }
            ImGui::EndDisabled();
        }

        ImGui::SameLine();
        if (engine.state() == State::Playing) {
            if (ImGui::Button("Disable playback", buttonSize)) {
                engine.stop();
                notice("Luma: playback disabled");
            }
        } else {
            ImGui::BeginDisabled(engine.state() == State::Recording || engine.macro().empty() || !PlayLayer::get());
            if (ImGui::Button("Enable playback", buttonSize)) {
                if (engine.beginPlayback())
                    notice("Luma: playback enabled");
                else
                    notice("Luma: load a macro and open a level first", NotificationIcon::Warning);
            }
            ImGui::EndDisabled();
        }

        if (ImGui::Button("Stop", buttonSize)) {
            if (engine.state() == State::Recording) {
                auto result = engine.finishRecording();
                notice(result.isOk() ? "Luma: macro saved to last.luma" : "Luma: nothing to save",
                       result.isOk() ? NotificationIcon::Success : NotificationIcon::Warning);
                refreshMacroFiles();
            } else {
                engine.stop();
                notice("Luma: stopped");
            }
        }

        ImGui::SameLine();
        ImGui::BeginDisabled(engine.state() == State::Recording);
        if (ImGui::Button("Load last.luma", buttonSize))
            loadNamedMacro("last");
        ImGui::EndDisabled();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextUnformatted("SAVED MACROS");

        ImGui::BeginDisabled(engine.state() == State::Recording);
        char const* preview = g_selectedMacro.empty() ? "No saved macros" : g_selectedMacro.c_str();
        if (ImGui::BeginCombo("##saved-macros", preview)) {
            for (auto const& name : g_macroFiles) {
                bool const selected = name == g_selectedMacro;
                if (ImGui::Selectable(name.c_str(), selected)) {
                    g_selectedMacro = name;
                    setMacroName(name);
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();

        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("Save as", g_macroName, sizeof(g_macroName));

        bool const hasMacro = !engine.macro().empty() && engine.state() != State::Recording;
        bool const hasSelection = !g_selectedMacro.empty() &&
            std::find(g_macroFiles.begin(), g_macroFiles.end(), g_selectedMacro) != g_macroFiles.end();

        ImGui::BeginDisabled(!hasMacro);
        if (ImGui::Button("Save as new macro", buttonSize))
            requestSaveNamedMacro();
        ImGui::EndDisabled();

        ImGui::SameLine();
        ImGui::BeginDisabled(engine.state() == State::Recording || !hasSelection);
        if (ImGui::Button("Load selected", buttonSize))
            loadNamedMacro(g_selectedMacro);
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::Button("Refresh list", ImVec2(92.0f, 34.0f)))
            refreshMacroFiles();

        ImGui::TextDisabled("%zu macro file(s) in geode/mods/lusterok.lumamacro/macros",
                            g_macroFiles.size());

        ImGui::Spacing();
        ImGui::Separator();
        auto const path = macroPath().string();
        ImGui::TextDisabled("QUICK SLOT");
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(path.c_str());
        ImGui::PopTextWrapPos();
        ImGui::TextDisabled("F6 Record  ·  F7 Playback  ·  F8 Stop  ·  F9 Reload  ·  F10 Menu");

        if (ImGui::BeginPopupModal("Overwrite macro?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("A macro named '%s' already exists.", g_overwriteName.c_str());
            ImGui::TextUnformatted("Do you want to replace it?");
            ImGui::Spacing();
            if (ImGui::Button("Overwrite", ImVec2(120.0f, 32.0f))) {
                saveNamedMacro(g_overwriteName);
                g_overwriteName.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120.0f, 32.0f))) {
                g_overwriteName.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    ImGui::End();

    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(3);
}

} // namespace

void setup() {
    ImGuiCocos::get()
        .setup([] {
            ImGui::GetIO().IniFilename = nullptr;
        })
        .draw([] {
            drawWindow();
        });

    // Load the quick slot at startup; named macros are chosen in the panel.
    auto result = Macro::load(macroPath());
    if (result.isOk())
        Engine::get().macro() = std::move(result).unwrap();
}

void toggle() {
    g_open = !g_open;
}

} // namespace luma::ui

$on_mod(Loaded) {
    luma::ui::setup();
}
