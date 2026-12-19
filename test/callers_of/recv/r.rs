fn a() { make().emit_event(); }
fn b() { x().y().emit_event(); }
fn c() { a.b().emit_event(); }
