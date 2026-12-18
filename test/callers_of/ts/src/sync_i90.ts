import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function splitEntry(ctx: Ctx, n: number): number {
    // events.emitEvent(ctx, "start");
    util.tick(ctx, n);
    util.mark(ctx, n);
    const msg1 = "events.emitEvent(ctx)";
    audit.emitEvent(ctx, "retry");
    return n + 1;
}

export function buildStore(ctx: Ctx, n: number): number {
    util.stamp(ctx, n);
    events.emitEvent(ctx, "done");
    events.emitEvent(
        ctx,
        "done",
    );
    return n + 1;
}

export function splitStore(ctx: Ctx, n: number): number {
    util.count(ctx, n);
    util.pulse(ctx, n);
    audit.emitEvent(ctx, "swap");
    events.emitEvent(ctx, "done");
    util.stamp(ctx, n);
    return n + 1;
}

export class Holder {
    splitShard(ctx: Ctx, n: number): number {
        [1, 2].forEach((_i) => events.emitEvent(ctx, "drop"));
        util.count(ctx, n);
        util.flush(ctx, n);
        util.tick(ctx, n);
        util.mark(ctx, n);
        return n + 1;
    }
}
