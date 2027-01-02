#pragma once
#include <map>
#include <string>
// NanoSVG does not apply Illustrator's embedded .class rules.
inline void plusVaseInlineStyles(std::string& xml){
    auto start=xml.find("<style");
    if(start==std::string::npos)return;
    const auto end=xml.find("</style>",start);
    if(end==std::string::npos||end-start>65536)return;
    std::map<std::string,std::string> classes;
    for(size_t p=start;p<end;){
        size_t open=xml.find('{',p),close=xml.find('}',open);
        if(open>=end||close>=end)break;
        size_t dot=xml.rfind('.',open);
        if(dot!=std::string::npos&&dot>=p){
            std::string name=xml.substr(dot+1,open-dot-1);
            name.erase(name.find_last_not_of(" \n\r\t")+1);
            std::string rule=xml.substr(open+1,close-open-1);
            if(!name.empty()&&name.size()<128&&name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos&&
               rule.size()<2048&&rule.find_first_of("<>\"")==std::string::npos)
                classes[name]=rule;
        }
        p=close+1;
    }
    if(classes.empty())return;
    std::string result;
    size_t from=0;
    for(size_t pos=0;(pos=xml.find("class=\"",pos))!=std::string::npos;){
        auto last=xml.find('"',pos+7);
        if(last==std::string::npos)break;
        auto it=classes.find(xml.substr(pos+7,last-pos-7));
        if(it!=classes.end()){
            result.append(xml,from,pos-from);
            result+="style=\""+it->second+"\"";
            if(result.size()>24000000)return;
            from=last+1;
        }
        pos=last+1;
    }
    result.append(xml,from);xml.swap(result);
}
