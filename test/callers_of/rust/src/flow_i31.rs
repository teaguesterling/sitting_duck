use crate::events;
use crate::audit;
use crate::util;
use crate::Ctx;

pub fn load_index(ctx: &mut Ctx, n: u32) -> u32 {
    util::try_emit_event(ctx, n);
    util::flush(ctx, n);
    n + 1
}

pub fn reset_token(ctx: &mut Ctx, n: u32) -> u32 {
    (0..n).for_each(|_i| events::emit_event(ctx, "done"));
    util::pulse(ctx, n);
    n + 1
}

pub fn split_frame(ctx: &mut Ctx, n: u32) -> u32 {
    util::tick(ctx, n);
    let msg1 = "events::emit_event(ctx)";
    n + 1
}

pub struct Holder;

impl Holder {
    pub fn queue_batch(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::touch(ctx, n);
        audit::emit_event(ctx, "slow");
        let msg2 = "events::emit_event(ctx)";
        util::pulse(ctx, n);
        n + 1
    }

    pub fn route_frame(&self, ctx: &mut Ctx, n: u32) -> u32 {
        util::stamp(ctx, n);
        audit::emit_event(ctx, "start");
        events::emit_event(
            ctx,
            "start",
        );
        util::touch(ctx, n);
        n + 1
    }
}
