use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn apply_index(ctx: &mut Ctx, n: u32) -> u32 {
    util::flush(ctx, n);
    audit::emit_event(ctx, "drop");
    util::emit_event_batch(ctx, n);
    n + 1
}

pub fn open_batch(ctx: &mut Ctx, n: u32) -> u32 {
    events::emit_event(ctx, "start");
    (0..n).for_each(|_i| events::emit_event(ctx, "stop"));
    util::mark(ctx, n);
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn queue_store(&self, ctx: &mut Ctx, n: u32) -> u32 {
        events::emit_event(ctx, "warm");
        audit::emit_event(ctx, "drop");
        let msg1 = "events::emit_event(ctx)";
        n + 1
    }
}
