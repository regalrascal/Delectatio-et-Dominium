#pragma once
#include <string_view>
#include <cstdint>
#include <string>
#include <algorithm>
#include <cctype>
namespace bridge {
inline std::string lower(std::string_view text) {
 std::string result(text); std::transform(result.begin(),result.end(),result.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));}); return result;
}
inline bool sexlabScript(std::string_view name) {
 auto s=lower(name);return s.starts_with("ssl") || s.starts_with("sexlab") || s.starts_with("ostim") || s.starts_with("othread");
}
inline int timeoutSeconds(int configured){return configured<=0?0:std::clamp(configured,5,1800);}
inline bool timeoutExpired(int seconds,double elapsed){return seconds>0 && elapsed>=seconds;}
struct Conditions { bool player{}, excluded{}, sexScene{}, enabled{}, apiReady{}, suspended{}; };
inline bool replaceAttachment(const Conditions& c) {return c.player && !c.excluded && !c.sexScene && c.enabled && c.apiReady && !c.suspended;}
inline bool acceptTarget(bool restricted, std::uint32_t baseID) {return !restricted || baseID==0x0000000E;}
inline bool animateTracking(bool force, bool controlsDisabled) {return force || controlsDisabled;}
inline bool useControlFallback(bool enabled,bool move,bool fight,bool excluded,bool sex,bool suspended) {return enabled && !move && !fight && !excluded && !sex && !suspended;}
}
