fn a() { f(g(1), ")").emit_event(); }
fn b() {
    x()
        .y()
        .emit_event();
}
