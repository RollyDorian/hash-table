#include "Bank.h"

#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <climits>
#include <stdexcept>
#include <vector>

namespace {
using Handle = BCRYPT_ALG_HANDLE;
struct Alg { Handle h = nullptr; ~Alg() { if (h) BCryptCloseAlgorithmProvider(h, 0); } };
struct Key { BCRYPT_KEY_HANDLE h = nullptr; ~Key() { if (h) BCryptDestroyKey(h); } };
void check(NTSTATUS s) { if (s < 0) throw std::runtime_error("Bank cryptographic operation failed"); }
std::string b64(const std::vector<unsigned char>& in) {
    static const char t[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; for (size_t i=0;i<in.size();i+=3) { unsigned v=(unsigned)in[i]<<16; if(i+1<in.size())v|=(unsigned)in[i+1]<<8; if(i+2<in.size())v|=in[i+2]; o+=t[(v>>18)&63];o+=t[(v>>12)&63];o+=i+1<in.size()?t[(v>>6)&63]:'=';o+=i+2<in.size()?t[v&63]:'='; } return o;
}
std::vector<unsigned char> un64(const std::string& s) {
    if(s.size()%4) throw std::runtime_error("Invalid bank envelope"); std::vector<unsigned char> o; unsigned acc=0,bits=0; bool pad=false;
    for(size_t i=0;i<s.size();++i){ unsigned char c=s[i]; if(c=='='){pad=true; if(i<s.size()-2)throw std::runtime_error("Invalid bank envelope");continue;} if(pad)throw std::runtime_error("Invalid bank envelope"); int v=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:c>='0'&&c<='9'?c-'0'+52:c=='+'?62:c=='/'?63:-1; if(v<0)throw std::runtime_error("Invalid bank envelope"); acc=(acc<<6)|v;bits+=6;if(bits>=8){bits-=8;o.push_back((acc>>bits)&255);}}
    return o;
}
}
std::string encryptBank(const std::string& plain,const std::string& password) {
    if(plain.size()>ULONG_MAX||password.size()>ULONG_MAX) throw std::runtime_error("Bank input too large");
    constexpr ULONG saltN=16, nonceN=12, tagN=16; std::vector<unsigned char> salt(saltN),nonce(nonceN),key(32),cipher(plain.size());
    check(BCryptGenRandom(nullptr,salt.data(),saltN,BCRYPT_USE_SYSTEM_PREFERRED_RNG)); check(BCryptGenRandom(nullptr,nonce.data(),nonceN,BCRYPT_USE_SYSTEM_PREFERRED_RNG));
    Alg a; check(BCryptOpenAlgorithmProvider(&a.h,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)); check(BCryptDeriveKeyPBKDF2(a.h,(PUCHAR)password.data(),(ULONG)password.size(),salt.data(),saltN,200000,key.data(),(ULONG)key.size(),0));
    Alg aes; check(BCryptOpenAlgorithmProvider(&aes.h,BCRYPT_AES_ALGORITHM,nullptr,0)); check(BCryptSetProperty(aes.h,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof(BCRYPT_CHAIN_MODE_GCM),0)); Key k; check(BCryptGenerateSymmetricKey(aes.h,&k.h,nullptr,0,key.data(),(ULONG)key.size(),0));
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info; BCRYPT_INIT_AUTH_MODE_INFO(info); info.pbNonce=nonce.data();info.cbNonce=nonceN; std::vector<unsigned char>tag(tagN);info.pbTag=tag.data();info.cbTag=tagN; ULONG done=0; check(BCryptEncrypt(k.h,(PUCHAR)plain.data(),(ULONG)plain.size(),&info,nullptr,0,cipher.data(),(ULONG)cipher.size(),&done,0));cipher.resize(done);
    std::vector<unsigned char> out={'B','A','N','K','1'};out.insert(out.end(),salt.begin(),salt.end());out.insert(out.end(),nonce.begin(),nonce.end());out.insert(out.end(),tag.begin(),tag.end());out.insert(out.end(),cipher.begin(),cipher.end()); return "BANK1\n"+b64(out);
}
std::string decryptBank(const std::string& env,const std::string& password) {
    if(env.rfind("BANK1\n",0)!=0)throw std::runtime_error("Invalid bank envelope"); auto d=un64(env.substr(6)); if(d.size()<49||std::string(d.begin(),d.begin()+5)!="BANK1")throw std::runtime_error("Invalid bank envelope");
    const unsigned char* salt=d.data()+5; const unsigned char* nonce=salt+16; const unsigned char* tag=nonce+12; const unsigned char* c=tag+16; size_t n=d.size()-49; if(n>ULONG_MAX||password.size()>ULONG_MAX)throw std::runtime_error("Bank input too large");
    std::vector<unsigned char> key(32),plain(n); Alg a;check(BCryptOpenAlgorithmProvider(&a.h,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG));check(BCryptDeriveKeyPBKDF2(a.h,(PUCHAR)password.data(),(ULONG)password.size(),(PUCHAR)salt,16,200000,key.data(),32,0)); Alg aes;check(BCryptOpenAlgorithmProvider(&aes.h,BCRYPT_AES_ALGORITHM,nullptr,0));check(BCryptSetProperty(aes.h,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof(BCRYPT_CHAIN_MODE_GCM),0));Key k;check(BCryptGenerateSymmetricKey(aes.h,&k.h,nullptr,0,key.data(),32,0));BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;BCRYPT_INIT_AUTH_MODE_INFO(info);info.pbNonce=(PUCHAR)nonce;info.cbNonce=12;info.pbTag=(PUCHAR)tag;info.cbTag=16;ULONG done=0;NTSTATUS st=BCryptDecrypt(k.h,(PUCHAR)c,(ULONG)n,&info,nullptr,0,plain.data(),(ULONG)plain.size(),&done,0);if(st<0)throw std::runtime_error("Bank authentication failed");return std::string(plain.begin(),plain.begin()+done);
}
