// C++ types that live in two files at once (templates, types in header files): an ARM Mac marks their names in the top bit and compares the text. Built three times:
// as library (-DLIB=1), as second library (-DLIB=2) and as the program. dynamic_cast, catch and == must find the same type across them.
#include <cstdio>
#include <typeinfo>
#include <typeindex>
#include <string>
struct Base { virtual ~Base() {} virtual int id() { return 1; } };
struct Side { virtual ~Side() {} int s = 7; };
template <class T> struct Box : Base { T v{}; int id() override { return 2; } };
template <class T> struct Both : Side, Box<T> { int id() override { return 3; } };
template <class T> struct Oops { T v; }; struct Fault : Oops<int> { };
#define PUB extern "C" __attribute__((visibility("default")))
#if LIB == 1
PUB Base *make(int k) { return k == 1 ? (Base *)new Box<int> : k == 2 ? (Base *)new Both<long> : new Box<char>; }
PUB void fling(int k) { if (k == 1) throw Oops<int>{41}; if (k == 2) { Fault f; f.v = 42; throw f; } throw (Base *)new Box<int>; }
PUB const std::type_info *type(void) { return &typeid(Box<int>); }
#elif LIB == 2
PUB int look(Base *b) { return (dynamic_cast<Box<int> *>(b) ? 1 : 0) | (dynamic_cast<Both<long> *>(b) ? 2 : 0) | (dynamic_cast<Side *>(b) ? 4 : 0) | (dynamic_cast<Box<long> *>(b) ? 8 : 0); }
#else
PUB Base *make(int); PUB void fling(int); PUB const std::type_info *type(void); PUB int look(Base *);
static int bad; static void is(const char *n, long a, long b) { printf("%s: %ld%s\n", n, a, a == b ? "" : " WRONG"); bad += a != b; }
int main() {
	Base *a = make(1), *b = make(2), *c = make(3);
	is("box", look(a), 1); is("both", look(b), 14); is("other", look(c), 0);
	is("box here", dynamic_cast<Box<int> *>(a) != nullptr, 1); is("side to box", dynamic_cast<Box<long> *>(dynamic_cast<Side *>(b)) != nullptr, 1); is("not a box", dynamic_cast<Box<int> *>(c) != nullptr, 0);
	is("same type", *type() == typeid(Box<int>), 1); is("same hash", std::type_index(*type()).hash_code() == std::type_index(typeid(Box<int>)).hash_code(), 1);
	int r = 0; try { fling(1); } catch (Oops<int> &o) { r = o.v; } catch (...) { r = -1; } is("caught", r, 41);
	r = 0; try { fling(2); } catch (Oops<int> &o) { r = o.v; } catch (...) { r = -1; } is("caught as its base", r, 42);
	r = 0; try { fling(3); } catch (Base *p) { r = p->id(); } catch (...) { r = -1; } is("caught a pointer", r, 2);
	is("name", std::string(typeid(Box<int>).name()) == "3BoxIiE", 1); puts(bad ? "NOT RIGHT" : "all right"); return bad != 0;
}
#endif
