#pragma once
// Test-only compatibility surface. Production Unreal source files are compiled unchanged.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>
using TCHAR=char; using int32=int32_t; using int64=int64_t; using uint8=uint8_t; using uint32=uint32_t;
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define GENERATED_BODY(...)
#define DOMINONLINE_API
#define FORCEINLINE inline
#define TEXT(x) x
#define ensureMsgf(test, ...) (test)
#define INDEX_NONE (-1)
#define MAX_int32 INT32_MAX
template<class T> auto MoveTemp(T& x){return std::move(x);}
struct FMath {template<class T> static T Min(T a,T b){return std::min(a,b);} template<class T> static T Max(T a,T b){return std::max(a,b);}};
template<class T> struct TNumericLimits {static T Max(){return std::numeric_limits<T>::max();}};
struct FString:std::string {using std::string::string; template<class... T> static FString Printf(const char* f,T... x){char b[128];std::snprintf(b,sizeof(b),f,x...);return FString(b);}};
inline uint32 GetTypeHash(uint8 x){return x;}
template<class T> class TArray:public std::vector<T>{public:
 using std::vector<T>::vector;
 int32 Num()const{return static_cast<int32>(this->size());} bool IsEmpty()const{return this->empty();}
 void Reserve(int32 n){this->reserve(n);} void Reset(int32 n=0){this->clear();this->reserve(n);} void SetNum(int32 n){this->resize(n);}
 void Add(const T& x){this->push_back(x);} void AddUnique(const T& x){if(!Contains(x))Add(x);}
 template<class... X> void Emplace(X... x){this->emplace_back(x...);}
 bool Contains(const T& x)const{return std::find(this->begin(),this->end(),x)!=this->end();}
 bool IsValidIndex(int32 i)const{return i>=0&&i<Num();}
 int32 IndexOfByKey(const T& x)const{auto i=std::find(this->begin(),this->end(),x);return i==this->end()?INDEX_NONE:static_cast<int32>(i-this->begin());}
 void RemoveAt(int32 i){this->erase(this->begin()+i);} void Insert(const T& x,int32 i){this->insert(this->begin()+i,x);} void Swap(int32 a,int32 b){std::swap((*this)[a],(*this)[b]);}
};
template<class T> class TSet:public TArray<T>{public:TSet()=default;TSet(const TArray<T>& x){for(const auto& v:x)Add(v);}void Add(const T& x){this->AddUnique(x);} void AddUnique(const T& x){if(!this->Contains(x))this->push_back(x);}};
template<class T> class TOptional {std::optional<T> v;public:TOptional()=default;TOptional(const T& x):v(x){} bool IsSet()const{return v.has_value();}const T& GetValue()const{return v.value();}void Reset(){v.reset();}TOptional& operator=(const T& x){v=x;return *this;}};
// Scripted test randomness, deliberately not Unreal's FRandomStream algorithm.
// Equal choice tapes verify dealer/selection rules, not engine PRNG bit parity.
class FRandomStream {mutable uint32 state; int32 forced;public:
 explicit FRandomStream(uint32 seed=1,int32 selected=-1):state(seed),forced(selected){}
 int32 RandHelper(int32 max)const{if(forced>=0)return forced%max;state=state*1664525u+1013904223u;return state%max;}
 int32 RandRange(int32 min,int32 max)const{return min+RandHelper(max-min+1);}
};
