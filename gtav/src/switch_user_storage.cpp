#include "switch_user_storage.h"
#include <switch.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <fcntl.h>
#include <unistd.h>
namespace gtav::startup {
namespace fs=std::filesystem;
namespace {
fs::path root;
bool legacy=false;
std::string Hex(const AccountUid& uid){
 char b[33];std::snprintf(b,sizeof b,"%016llx%016llx",(unsigned long long)uid.uid[0],(unsigned long long)uid.uid[1]);return b;
}
bool ValidOwner(std::string_view s){
 if(s.size()!=32)return false;
 for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
 return s.find_first_not_of('0')!=s.npos;
}
bool Claim(const fs::path& p,const std::string& uid){
 // O_EXCL prevents another session from silently taking ownership. On interrupted
 // or invalid marker creation, stop safely; never expose legacy saves to another UID.
 int fd=::open(p.string().c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
 if(fd<0)return false;
 const auto bytes=uid+"\n";
 const bool wrote=::write(fd,bytes.data(),bytes.size())==static_cast<ssize_t>(bytes.size());
 const bool synced=wrote&&::fsync(fd)==0;
 const bool closed=::close(fd)==0;
 return synced&&closed;
}
bool ReadOwner(const fs::path& p,std::string& uid){
 std::error_code ec;
 if(fs::is_symlink(p,ec)||ec||fs::file_size(p,ec)!=33||ec)return false;
 std::ifstream f(p,std::ios::binary);return bool(std::getline(f,uid))&&ValidOwner(uid)&&f.peek()==std::char_traits<char>::eof();
}
}
bool SelectSessionUser(){
 try{
  root.clear();legacy=false;
  if(R_FAILED(accountInitialize(AccountServiceType_Application)))return false;
  struct AccountGuard{~AccountGuard(){accountExit();}} guard;
  AccountUid uid{};
  if(R_FAILED(accountGetPreselectedUser(&uid))||!accountUidIsValid(&uid)){
   PselUserSelectionSettings settings{};
   settings.is_unqualified_user_selectable=1;
   if(R_FAILED(pselShowUserSelector(&uid,&settings))||!accountUidIsValid(&uid))return false;
  }
  AccountProfile profile{};
  if(R_FAILED(accountGetProfile(&profile,uid)))return false;
  AccountProfileBase base{};
  const Result got=accountProfileGet(&profile,nullptr,&base);accountProfileClose(&profile);
  if(R_FAILED(got))return false;
  const std::string id=Hex(uid);
  const auto data=rex::filesystem::GetExecutableFolder()/"data";
  const auto old=data/"user";
  const auto marker=data/".gtav-legacy-owner";
  std::error_code ec;
  fs::create_directories(data,ec);if(ec)return false;
  const bool marked=fs::exists(marker,ec);if(ec)return false;
  if(marked){
   std::string owner;if(!ReadOwner(marker,owner))return false;
   legacy=owner==id;
  }else{
   const bool existing=fs::exists(old/"B13EBABEBABEBABE",ec);if(ec)return false;
   if(existing){
    const auto decision=ConfirmLegacySave(std::string_view(base.nickname,strnlen(base.nickname,sizeof base.nickname)));
    if(decision==LegacyChoice::Cancel)return false;
    if(decision==LegacyChoice::Claim){
     // Do not hide a new campaign already created by this account.
     if(fs::exists(data/"users"/id/"B13EBABEBABEBABE",ec)||ec)return false;
     if(!Claim(marker,id))return false;
     std::string owner;if(!ReadOwner(marker,owner)||owner!=id)return false;
     legacy=true;
    }
   }
  }
  root=legacy?old:data/"users"/id;
  // Do not fall back to the shared guest root on an error.
  fs::create_directories(root,ec);return !ec;
 }catch(...){root.clear();return false;}
}
const fs::path& SessionUserRoot(){return root;}
void LogSessionUser(){REXLOG_INFO("[diag:BOOT] account_storage={} legacy_owner={}",root.empty()?"unavailable":"selected",legacy);}
}
