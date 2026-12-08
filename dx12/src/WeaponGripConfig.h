#pragma once
#include "ModConfig.h"
#include "WeaponCalibration.h"
#include <string>
#include <cwchar>
#include <locale.h>

namespace WeaponGripConfig {
inline const wchar_t* Keys[]{L"PrimaryL",L"PrimaryR",L"SupportL",L"SupportR"};
struct InvariantLocale { _locale_t value{_create_locale(LC_NUMERIC,"C")};~InvariantLocale(){if(value)_free_locale(value);} };inline InvariantLocale numbers;
inline std::wstring Section(uint64_t asset){wchar_t text[64];swprintf_s(text,L"WeaponGrip.%016llX",static_cast<unsigned long long>(asset));return text;}
inline std::wstring Encode(const ArmIkMath::M& pose){if(!numbers.value)return {};std::wstring text;for(unsigned i=0;i<12;++i){wchar_t n[48];_swprintf_s_l(n,48,L"%.9g",numbers.value,double(pose.v[i]));if(i)text+=L",";text+=n;}return text;}
inline bool Decode(const wchar_t* text,ArmIkMath::M& pose){if(!numbers.value||!text||!*text)return false;for(unsigned i=0;i<12;++i){wchar_t* end{};pose.v[i]=_wcstof_l(text,&end,numbers.value);if(end==text||!std::isfinite(pose.v[i]))return false;while(*end==L' '||*end==L'\t')++end;if(i<11){if(*end!=L',')return false;text=end+1;}else if(*end)return false;}return WeaponProfiles::Valid(pose);}
inline void Load(){
 WeaponProfiles::Clear();if(ModConfig::path.empty())return;wchar_t sections[65536]{};const auto n=GetPrivateProfileSectionNamesW(sections,65536,ModConfig::path.c_str());if(n>=65534)return;
 for(const wchar_t* section=sections;*section;section+=wcslen(section)+1){if(wcsncmp(section,L"WeaponGrip.",11)||wcslen(section)!=27)continue;wchar_t* end{};const auto asset=_wcstoui64(section+11,&end,16);if(!asset||*end)continue;
  for(unsigned slot=0;slot<4;++slot){wchar_t text[768]{};GetPrivateProfileStringW(section,Keys[slot],L"",text,768,ModConfig::path.c_str());ArmIkMath::M pose;if(Decode(text,pose))WeaponProfiles::Put(asset,slot,pose);}
 }
}
inline bool Prepare(const std::wstring& section,const wchar_t* key,const wchar_t* value,std::wstring& temporary){
 if(ModConfig::path.empty())return false;temporary=ModConfig::path+L".tmp";WritePrivateProfileStringW(nullptr,nullptr,nullptr,ModConfig::path.c_str());
 if(GetFileAttributesW(ModConfig::path.c_str())!=INVALID_FILE_ATTRIBUTES){if(!CopyFileW(ModConfig::path.c_str(),temporary.c_str(),FALSE))return false;}
 else{auto f=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(f==INVALID_HANDLE_VALUE)return false;CloseHandle(f);}
 const bool ok=WritePrivateProfileStringW(section.c_str(),key,value,temporary.c_str())!=FALSE;WritePrivateProfileStringW(nullptr,nullptr,nullptr,temporary.c_str());if(!ok)DeleteFileW(temporary.c_str());return ok;
}
inline bool Save(const WeaponCalibration::Save& save){
 if(!save.asset||save.slot>=4||!WeaponProfiles::Valid(save.pose)||!WeaponProfiles::CanStore(save.asset))return WeaponCalibration::Complete(save,[]{return false;});
 std::lock_guard lock(ModConfig::mutex);std::wstring temporary;const auto text=Encode(save.pose);const bool prepared=Prepare(Section(save.asset),Keys[save.slot],text.c_str(),temporary);
 const bool ok=WeaponCalibration::Complete(save,[&]{if(!prepared||text.empty()||!MoveFileExW(temporary.c_str(),ModConfig::path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return false;WritePrivateProfileStringW(nullptr,nullptr,nullptr,ModConfig::path.c_str());return WeaponProfiles::Put(save.asset,save.slot,save.pose);});
 if(!temporary.empty())DeleteFileW(temporary.c_str());return ok;
}
inline bool Reset(uint64_t asset){
 if(!asset)return false;std::lock_guard lock(ModConfig::mutex);std::wstring temporary;if(!Prepare(Section(asset),nullptr,nullptr,temporary))return false;
 const bool ok=MoveFileExW(temporary.c_str(),ModConfig::path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;if(!ok){DeleteFileW(temporary.c_str());return false;}WritePrivateProfileStringW(nullptr,nullptr,nullptr,ModConfig::path.c_str());WeaponProfiles::Remove(asset);return true;
}
}
