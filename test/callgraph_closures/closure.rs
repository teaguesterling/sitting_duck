mod events { pub fn emit_event(_i: u32) {} }
pub fn apply_shard(items: Vec<u32>) {
    items.iter().for_each(|_i| events::emit_event(1));
}
