// A program with its own operator new and delete: they count for the C++ library too, in all forms the library uses (types, sizes, alignment, arrays).
#include <new>
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>
#include <sstream>
#include <map>
#include <algorithm>
#include <memory>
#include <filesystem>
#include <regex>
#include <functional>
#include <thread>
#include <future>
static std::atomic<long> made,foreign,aligned;alignas(65536) static char pool[1<<25];static std::atomic<size_t> at;
static bool mine(void*p){return (char*)p>=pool&&(char*)p<pool+sizeof pool;}
static void*get(size_t n,size_t a){made++;size_t o=at.fetch_add(n+a);o=(o+a-1)&~(a-1);if(o+n>sizeof pool)abort();return pool+o;}
static void put(void*p){if(p&&!mine(p))foreign++;}
void*operator new(size_t n){return get(n,16);}
void*operator new(size_t n,std::align_val_t a){if((size_t)a<16||(size_t)a>65536)abort();aligned++;return get(n,(size_t)a);}
void operator delete(void*p)noexcept{put(p);}
void operator delete(void*p,std::align_val_t a)noexcept{if((size_t)a<16||(size_t)a>65536)abort();aligned--;put(p);}
struct alignas(64) wide{char c[64];};
#define SAY(what,...) {long a=made.load();{__VA_ARGS__;}printf("%s made %d foreign %ld aligned %ld\n",what,made.load()>a,foreign.load(),aligned.load());}
int main(){
 SAY("strings",std::vector<std::string>v;for(int i=0;i<40;i++){std::ostringstream o;o<<i<<" a long text for the heap, so no short form "<<i;v.push_back(o.str());v.back()+=std::string(50,(char)(65+i%20));}std::sort(v.begin(),v.end());std::string j;for(auto&s:v)j+=s;std::string k=std::move(j);v.erase(v.begin(),v.begin()+10))
 SAY("string",std::string s(100,'a');s.append(300,'b');s.resize(1000);s.insert(5,s))
 SAY("map",std::map<int,std::string>m;for(int i=0;i<50;i++)m[i]=std::string(40,'x'))
 SAY("stream",std::ostringstream o;for(int i=0;i<100;i++)o<<i<<" some text";std::string s=o.str())
 SAY("array",int*volatile p=new int[1000];delete[]p;int*volatile q=new(std::nothrow)int[10];delete[]q)
 SAY("aligned",auto*p=new wide;delete p;auto*q=new wide[9];delete[]q;std::vector<wide>v(20);v.resize(50))
 SAY("path",std::filesystem::path p("/usr/lib/a long enough name for the heap/x.txt");std::string s=p.parent_path().string()+p.extension().string())
 SAY("regex",std::regex r("([a-z]+)-([0-9]+)");std::smatch m;std::string s="hello-1234";if(!std::regex_match(s,m,r)||m[2]!="1234")puts("wrong"))
 SAY("function",std::function<int(int)>f;std::string big(200,'z');f=[big](int i){return big[i];};if(f(3)!='z')puts("wrong"))
 SAY("shared",auto p=std::make_shared<std::string>(300,'q');auto q=p;p.reset())
 SAY("error",try{throw std::runtime_error(std::string(100,'e'));}catch(std::exception&e){if(std::string(e.what()).size()!=100)puts("wrong");})
 SAY("error copied",std::exception_ptr e;try{throw std::out_of_range(std::string(200,'o'));}catch(...){e=std::current_exception();}try{std::rethrow_exception(e);}catch(std::logic_error&x){std::logic_error y("short");y=x;if(std::string(y.what()).size()!=200)puts("wrong");})
 SAY("thread",std::promise<std::string>p;auto f=p.get_future();std::thread t([&]{p.set_value_at_thread_exit(std::string(90,'t'));});t.join();if(f.get().size()!=90)puts("wrong"))
 SAY("async",auto f=std::async(std::launch::async,[]{std::vector<std::string>v(30,std::string(70,'v'));return v;});if(f.get().size()!=30)puts("wrong"))
 puts("end");}
