use crate::events::emit_event as notify;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn open_entry(ctx: &mut Ctx, n: u32) -> u32 {
    util::flush(ctx, n);
    // notify(ctx, "drop");
    let msg1 = "notify(ctx)";
    util::pulse(ctx, n);
    n + 1
}

pub fn build_batch(ctx: &mut Ctx, n: u32) -> u32 {
    util::drain(ctx, n);
    notify(ctx, "drop");
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn flush_index(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::touch(ctx, n);
        audit::emit_event(ctx, "done");
        n + 1
    }

    pub fn merge_route(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::flush(ctx, n);
        util::count(ctx, n);
        util::try_emit_event(ctx, n);
        n + 1
    }
}
