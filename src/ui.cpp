#include "ui.hpp"

#include "macro.hpp"

#include <Geode/Geode.hpp>
#include <imgui-cocos.hpp>
#include <imgui.h>

#include <filesystem>
#include <string>

using namespace geode::prelude;

namespace luma::ui {

namespace {

bool g_open = false;

void notice(std::string const& text, NotificationIcon icon = NotificationIcon::Info) {
    Notification::create(text, icon)->show();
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

    auto& engine = Engine::get();
    ImGui::SetNextWindowSize(ImVec2(390.0f, 315.0f), ImGuiCond_FirstUseEver);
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
                notice(result.isOk() ? "Luma: macro saved" : "Luma: nothing to save",
                       result.isOk() ? NotificationIcon::Success : NotificationIcon::Warning);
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
                notice(result.isOk() ? "Luma: macro saved" : "Luma: nothing to save",
                       result.isOk() ? NotificationIcon::Success : NotificationIcon::Warning);
            } else {
                engine.stop();
                notice("Luma: stopped");
            }
        }

        ImGui::SameLine();
        ImGui::BeginDisabled(engine.state() == State::Recording);
        if (ImGui::Button("Load last.luma", buttonSize)) {
            auto result = Macro::load(macroPath());
            if (result.isOk()) {
                engine.stop();
                engine.macro() = std::move(result).unwrap();
                notice("Luma: last.luma loaded", NotificationIcon::Success);
            } else {
                notice("Luma: couldn't load last.luma", NotificationIcon::Error);
            }
        }
        ImGui::EndDisabled();

        bool const canSave = engine.state() != State::Recording && !engine.macro().empty();
        ImGui::BeginDisabled(!canSave);
        if (ImGui::Button("Save macro", ImVec2(-1.0f, 30.0f))) {
            auto result = engine.macro().save(macroPath());
            notice(result.isOk() ? "Luma: last.luma saved" : "Luma: save failed",
                   result.isOk() ? NotificationIcon::Success : NotificationIcon::Error);
        }
        ImGui::EndDisabled();

        ImGui::Spacing();
        ImGui::Separator();
        auto const path = macroPath().string();
        ImGui::TextDisabled("FILE");
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(path.c_str());
        ImGui::PopTextWrapPos();
        ImGui::TextDisabled("F6 Record  ·  F7 Playback  ·  F8 Stop  ·  F9 Reload  ·  F10 Menu");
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

    // Load the last saved macro on startup, so the panel is immediately useful.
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
