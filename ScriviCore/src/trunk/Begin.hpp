#pragma once
// [SP-302] T-0930 (EP-065 Q14; Sprint Q2–Q6, Q13–Q15; spec §6.7): what a Mosaic's order becomes in a new work. Pure: the scenes,
// in order, each with its words, outline, tags, To Dos and where it came from; scrivi_mosaic_begin writes them.

#include "schemas/SceneMetaJson.hpp"
#include "util/Json.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace scrivi::trunk {

struct BeginScene {
    bool        opensChapter = false;   // Q3: a chapter heading stood before it in its passage
    std::string chapterTitle, title, status, text, outline;
    std::vector<std::string> tags;
    std::vector<schemas::SceneTodoItem> todo;
    std::string projectID, workTitle, eventID, sceneID, chapterFrom, sceneFrom, takenAt;   // empty: a scene planned from a note
    std::string source;                 // [SP-314]: a whole work's version (as in `works`), when its tile names one
    std::size_t offset = 0, length = 0;
};

struct BeginPlan {
    std::vector<BeginScene> scenes;
    std::size_t planned = 0;                    // empty scenes, from notes in the order (Q13)
    std::size_t works = 0, notesLeft = 0;       // whole works that go in; notes neither in the order nor connected to it
    std::vector<std::string> unread;            // titles of the works in the order that could not be read
};

// [SP-314]: a work tile's key in `works` and in the options' `sources`: its version, or its projectID when it was placed before there were any.
std::string workKey(const util::JsonDoc& tile);

// [SP-312]: `works`: `workKey` → every scene of that work, in order, its chapters' first ones opening them. One not there could not be read.
BeginPlan planBegin(const util::JsonDoc& mosaic, const std::map<std::string, std::vector<BeginScene>>& works = {});

}  // namespace scrivi::trunk
