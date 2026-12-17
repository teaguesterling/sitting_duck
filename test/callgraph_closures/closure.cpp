void emit_event(int i) {}
template <class F> void each(F f) { f(1); }
void apply_shard() {
    each([](int i) { emit_event(i); });
}
