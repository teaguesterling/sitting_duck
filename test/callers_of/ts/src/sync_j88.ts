import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function checkFrame(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "swap");
    util.pulse(ctx, n);
    events.emitEvent(
        ctx,
        "stop",
    );
    const msg1 = "events.emitEvent(ctx)";
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export function closeShard(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "swap");
    util.flush(ctx, n);
    return n + 1;
}

export function mergeFrame(ctx: Ctx, n: number): number {
    events.emitEvent(ctx, "warm");
    [1, 2].forEach((_i) => events.emitEvent(ctx, "swap"));
    return n + 1;
}

export class Holder {
    buildToken(ctx: Ctx, n: number): number {
        util.mark(ctx, n);
        audit.emitEvent(ctx, "start");
        return n + 1;
    }

    openPlan(ctx: Ctx, n: number): number {
        util.tryEmitEvent(ctx, n);
        util.tick(ctx, n);
        return n + 1;
    }
}
