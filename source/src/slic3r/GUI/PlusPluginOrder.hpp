#pragma once
#include "ToolbarLayout.hpp"
#include <wx/string.h>
namespace Slic3r::GUI::PlusPluginOrder {
struct Tool {std::string id;wxString label;};
inline std::vector<Tool> catalog;
inline constexpr const char* key="plus_plugin_positions";
inline int index(const std::string& id){
    for(size_t i=0;i<catalog.size();++i)if(catalog[i].id==id)return int(i);
    return -1;
}
inline bool isPlugin(const std::string& id){return id.rfind("plus_plugin/",0)==0;}
// Only enrich the two PLUS views. The native gizmo enum and the legacy Pages
// registry are independent of this list and must never receive script IDs.
inline void attach(ToolbarLayout& layout){
    auto& bar=layout.gizmos;
    std::set<std::string> seen;
    auto saved=layout.extra.find(key);
    if(saved!=layout.extra.end()&&saved->is_array())for(auto& row:*saved){
        if(!row.is_object()||!row.contains("id")||!row["id"].is_string())continue;
        auto id=row["id"].get<std::string>();
        if(index(id)<0||!seen.insert(id).second)continue;
        auto before=row.contains("before")&&row["before"].is_string()?row["before"].get<std::string>():"";
        auto pos=std::find(bar.order.begin(),bar.order.end(),before);
        bar.order.insert(pos,id);
        if(row.contains("hidden")&&row["hidden"]==true)bar.hidden.insert(id);
    }
    for(auto& tool:catalog)if(!seen.count(tool.id))bar.order.push_back(tool.id);
}
inline ToolbarLayout detach(ToolbarLayout layout){
    auto& bar=layout.gizmos;
    auto rows=nlohmann::json::array();
    std::set<std::string> saved;
    for(auto it=bar.order.begin();it!=bar.order.end();++it)if(isPlugin(*it)){
        auto next=std::find_if(it+1,bar.order.end(),[](auto& id){return !isPlugin(id);});
        rows.push_back({{"id",*it},{"before",next==bar.order.end()?"":*next},{"hidden",bar.hidden.erase(*it)>0}});
        saved.insert(*it);
    }
    // Preserve positions while the owning package is temporarily disabled.
    if(layout.extra.contains(key))for(auto& old:layout.extra[key])
        if(old.is_object()&&old.contains("id")&&old["id"].is_string()&&!saved.count(old["id"].get<std::string>()))rows.push_back(old);
    if(!rows.empty())layout.extra[key]=rows;
    bar.order.erase(std::remove_if(bar.order.begin(),bar.order.end(),isPlugin),bar.order.end());
    return layout;
}
}
