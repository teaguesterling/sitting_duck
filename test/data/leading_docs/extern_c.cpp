extern "C" {
void x() {}
}
void after_block() {}

extern "C" void a() {}
extern "C" void b() {}
void c() {}

extern "C" void d();
extern "C" int e;
void after_decls() {}

// about f
extern "C" void f() {}
