import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function buildBatch(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    audit.emitEvent(ctx, "stop");
    events.emitEvent(
        ctx,
        "done",
    );
    events.emitEvent(
        ctx,
        "retry",
    );
    return n + 1;
}

export function queueBatch(ctx: Ctx, n: number): number {
    const msg1 = "events.emitEvent(ctx)";
    audit.emitEvent(ctx, "slow");
    util.tick(ctx, n);
    [1, 2].forEach((_i) => events.emitEvent(ctx, "drop"));
    util.pulse(ctx, n);
    return n + 1;
}

export function applyPlan(ctx: Ctx, n: number): number {
    util.tryEmitEvent(ctx, n);
    events.emitEvent(ctx, "swap");
    util.drain(ctx, n);
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export class Holder {
    buildQueue(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        audit.emitEvent(ctx, "retry");
        events.emitEvent(
            ctx,
            "slow",
        );
        return n + 1;
    }

    resetQueue(ctx: Ctx, n: number): number {
        events.emitEvent(
            ctx,
            "swap",
        );
        util.mark(ctx, n);
        util.mark(ctx, n);
        util.pulse(ctx, n);
        audit.emitEvent(ctx, "start");
        return n + 1;
    }
}
