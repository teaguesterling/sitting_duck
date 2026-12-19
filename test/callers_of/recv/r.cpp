void a() { make().emit_event(); }
void b() { x().y().emit_event(); }
void c() { a.b().emit_event(); }
