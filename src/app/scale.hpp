#pragma once
#include <imgui.h>

namespace le::app{

// a length in pixels at normal size, adjusted for --ui-scale
inline float scaled(float pixels){return pixels*ImGui::GetStyle().FontScaleMain;}

}
