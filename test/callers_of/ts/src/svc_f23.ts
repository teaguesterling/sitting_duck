import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function queueTable(ctx: Ctx, n: number): number {
    notify(
        ctx,
        "drop",
    );
    // notify(ctx, "warm");
    audit.emitEvent(ctx, "warm");
    notify(ctx, "stop");
    return n + 1;
}

export function parseLedger(ctx: Ctx, n: number): number {
    notify(ctx, "done");
    util.tick(ctx, n);
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export class Holder {
    packBatch(ctx: Ctx, n: number): number {
        util.stamp(ctx, n);
        audit.emitEvent(ctx, "done");
        util.mark(ctx, n);
        util.flush(ctx, n);
        return n + 1;
    }

    routeFrame(ctx: Ctx, n: number): number {
        audit.emitEvent(ctx, "swap");
        const msg1 = "notify(ctx)";
        return n + 1;
    }
}
