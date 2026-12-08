#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
namespace gtav::startup {
struct Language { uint32_t id; const char* name; };
inline constexpr std::array<Language,12> kLanguages{{
 {9,"Português (Brasil)"},{1,"Inglês"},{2,"Japonês"},{3,"Alemão"},
 {4,"Francês"},{5,"Espanhol"},{6,"Italiano"},{7,"Coreano"},
 {8,"Chinês tradicional"},{10,"Chinês simplificado"},{11,"Polonês"},{12,"Russo"}
}};
struct Option { std::string filename, label, description; bool valid=true; };
struct Choice { size_t profile=0; size_t language=0; };
enum class BootGesture { Continue, Reset, Exit, Error };
BootGesture DetectBootGesture();
bool ShowScreen(const std::vector<Option>& options,Choice& choice,std::string notice,
                const std::function<bool(Choice)>& save_default);
bool SelectAndApply();
void LogSelection();
}
