// SPDX-License-Identifier: GPL-3.0-or-later
#include <wh/sdl/files/folder_dialog.hh>

#include <files/folder_answers.hh>
#include <input/registered_events.hh>

#include <wh/sdl/messages.hh>
#include <wh/utils/utf8.hh>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_events.h>

#include <cstdint>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace wh::sdl {

namespace {

// SDL's callback, with `userdata` the answers the dialog handed it, which the
// callback then owns.
void SDLCALL answered(void* userdata, const char* const* chosen, int /*filter*/) {
    const std::unique_ptr<std::shared_ptr<FolderAnswers>> answers(
        static_cast<std::shared_ptr<FolderAnswers>*>(userdata));
    // SDL's error is the thread's own, so it's read here.
    (*answers)->answer(chosen, chosen == nullptr ? last_error() : std::string());
}

std::string decode_percent(std::string_view text) {
    const auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            const int hi = hex(text[i + 1]);
            const int lo = hex(text[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(text[i]);
    }
    return out;
}

// Android's document picker returns a content:// URI, not a filesystem path.
// Try to turn common document-tree URIs into a real path; otherwise keep the
// URI so the caller can show a clear error.
std::filesystem::path from_document_id(std::string id) {
    // Document ids sometimes include "raw:/...".
    constexpr std::string_view kRaw = "raw:";
    if (std::string_view(id).starts_with(kRaw)) {
        return utils::utf8_path(id.substr(kRaw.size()));
    }
    const std::string_view kPrimary = "primary:";
    if (std::string_view(id).starts_with(kPrimary)) {
        const std::string tail = id.substr(kPrimary.size());
        return std::filesystem::path("/storage/emulated/0") / std::filesystem::path(utils::utf8_path(tail));
    }
    // A secondary volume: <id>:<path>
    const std::size_t colon = id.find(':');
    if (colon != std::string::npos && colon > 0) {
        const std::string volume = id.substr(0, colon);
        const std::string tail = id.substr(colon + 1);
        return std::filesystem::path("/storage") / volume / std::filesystem::path(utils::utf8_path(tail));
    }
    return {};
}

std::filesystem::path chosen_folder_path(const char* chosen) {
    const std::string text = chosen;
    constexpr std::string_view kTree = "content://com.android.externalstorage.documents/tree/";
    if (std::string_view(text).starts_with(kTree)) {
        std::string rest = decode_percent(text.substr(kTree.size()));
        // Some pickers append /document/<id>.
        const std::size_t doc = rest.find("/document/");
        if (doc != std::string::npos) {
            rest = rest.substr(doc + std::string_view("/document/").size());
        }
        if (auto path = from_document_id(rest); !path.empty()) {
            return path;
        }
    }
    constexpr std::string_view kDoc = "content://com.android.externalstorage.documents/document/";
    if (std::string_view(text).starts_with(kDoc)) {
        const std::string rest = decode_percent(text.substr(kDoc.size()));
        if (auto path = from_document_id(rest); !path.empty()) {
            return path;
        }
    }
    constexpr std::string_view kFile = "file://";
    if (std::string_view(text).starts_with(kFile)) {
        return utils::utf8_path(decode_percent(text.substr(kFile.size())));
    }
    return utils::utf8_path(text);
}

}  // namespace

FolderAnswer folder_answer(const char* const* chosen, const std::string& error) {
    if (chosen == nullptr) {
        return DialogFailed{.error = error};
    }

    if (*chosen == nullptr) {
        return DialogCancelled{};
    }

    return FolderChosen{.folder = chosen_folder_path(*chosen)};
}

bool FolderAnswers::begin() {
    const std::scoped_lock lock(mutex_);
    if (open_) {
        return false;
    }

    open_ = true;
    answer_.reset();
    return true;
}

void FolderAnswers::answer(const char* const* chosen, const std::string& error) {
    FolderAnswer answer = folder_answer(chosen, error);
    {
        const std::scoped_lock lock(mutex_);
        open_ = false;
        answer_ = std::move(answer);
    }

    // SDL's queue takes events from any thread.
    if (const std::uint32_t type = folder_dialog_answered_type(); type != 0) {
        SDL_Event answered{};
        answered.type = type;
        SDL_PushEvent(&answered);
    }
}

std::optional<FolderAnswer> FolderAnswers::take() {
    const std::scoped_lock lock(mutex_);
    return std::exchange(answer_, std::nullopt);
}

FolderDialog::FolderDialog() : answers_(std::make_shared<FolderAnswers>()) {}

void FolderDialog::open(const Window& window, const std::filesystem::path& start) {
    // SDL may answer before it returns, as when it can't open a dialog, so
    // nothing is locked while it's called.
    if (!answers_->begin()) {
        return;
    }

    // SDL copies the location before it returns.
    const std::string location = utils::utf8_text(start);
    auto held = std::make_unique<std::shared_ptr<FolderAnswers>>(answers_);
    SDL_ShowOpenFolderDialog(&answered, held.release(), window.get(), location.empty() ? nullptr : location.c_str(),
                             false);
}

std::optional<FolderAnswer> FolderDialog::take_answer() { return answers_->take(); }

}  // namespace wh::sdl
