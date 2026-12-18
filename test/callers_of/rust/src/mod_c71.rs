use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn apply_slot(ctx: &mut Ctx, n: u32) -> u32 {
    (0..n).for_each(|_i| events::emit_event(ctx, "start"));
    util::emit_event_batch(ctx, n);
    n + 1
}

pub fn sync_batch(ctx: &mut Ctx, n: u32) -> u32 {
    audit::emit_event(ctx, "start");
    audit::emit_event(ctx, "start");
    n + 1
}

pub fn build_queue(ctx: &mut Ctx, n: u32) -> u32 {
    // events::emit_event(ctx, "retry");
    let msg1 = "events::emit_event(ctx)";
    audit::emit_event(ctx, "drop");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn pack_batch(&self, ctx: &mut Ctx, n: u32) -> u32 {
        // events::emit_event(ctx, "done");
        util::count(ctx, n);
        let msg2 = "events::emit_event(ctx)";
        n + 1
    }
}
