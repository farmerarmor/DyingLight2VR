#pragma once
#include "ModOptions.h"
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace ModConfig {
inline std::wstring path;inline std::mutex mutex;
inline std::wstring Wide(const char* s){return {s,s+strlen(s)};}
inline void Init(HMODULE module){wchar_t file[MAX_PATH]{};if(GetModuleFileNameW(module,file,MAX_PATH)){path=file;auto slash=path.find_last_of(L"\\/");path.resize(slash==std::wstring::npos?0:slash+1);path+=L"DyingLight2VR.ini";}}
inline void Load(){
 if(path.empty())return;
 // Load dependent upper bounds first, then the entry thresholds.
 auto read=[](ModOptions::Key key){const auto& row=ModOptions::Catalog[size_t(key)];wchar_t text[96]{};auto fallback=std::to_wstring(row.initial);GetPrivateProfileStringW(Wide(row.section).c_str(),Wide(row.name).c_str(),fallback.c_str(),text,96,path.c_str());wchar_t* end{};float value=wcstof(text,&end);if(end!=text&&*end==0&&std::isfinite(value))ModOptions::Set(key,value);};
 read(ModOptions::Key::BlockExit);read(ModOptions::Key::FullSpeed);
 for(const auto& row:ModOptions::Catalog)if(row.key!=ModOptions::Key::BlockExit&&row.key!=ModOptions::Key::FullSpeed)read(row.key);
}
inline bool SaveMany(std::span<const ModOptions::Change> changes){
 if(path.empty())return false;std::lock_guard lock(mutex);
 std::vector<ModOptions::Change> valid;for(auto [key,value]:changes){if(size_t(key)>=ModOptions::Count||!std::isfinite(value))return false;valid.emplace_back(key,ModOptions::Normalize(key,value));}
 // Keep comments, unrelated sections and personal calibration keys intact.
 // Commit all six pose values together, never a partial new calibration.
 auto temporary=path+L".tmp";WritePrivateProfileStringW(nullptr,nullptr,nullptr,path.c_str());
 if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES){if(!CopyFileW(path.c_str(),temporary.c_str(),FALSE))return false;}
 else {auto f=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(f==INVALID_HANDLE_VALUE)return false;CloseHandle(f);}
 bool ok=true;for(auto [key,value]:valid){const auto& row=ModOptions::Catalog[size_t(key)];wchar_t text[80];swprintf_s(text,L"%.6f",double(value));if(!WritePrivateProfileStringW(Wide(row.section).c_str(),Wide(row.name).c_str(),text,temporary.c_str())){ok=false;break;}}
 WritePrivateProfileStringW(nullptr,nullptr,nullptr,temporary.c_str());
 if(ok)ok=MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
 if(!ok){DeleteFileW(temporary.c_str());return false;}
 WritePrivateProfileStringW(nullptr,nullptr,nullptr,path.c_str());return ModOptions::SetMany(valid);
}
inline bool Save(ModOptions::Key key,float value){const ModOptions::Change c{key,value};return SaveMany(std::span(&c,1));}
}
