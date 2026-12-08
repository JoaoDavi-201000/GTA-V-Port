// Pure guard used by the revision 2 deko3d optimization and host tests.
#pragma once
#include <cstdint>
namespace plume {
constexpr bool PortCanSkipColorRebind(bool enabled,bool same_object,bool depth,bool depth_dirty,bool pending,uint64_t serial,uint64_t bound){
 return enabled&&same_object&&!depth&&!depth_dirty&&!pending&&serial!=0&&serial==bound;
}
}
