import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function splitEntry(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    events.emitEvent(ctx, "swap");
    util.tick(ctx, n);
    events.emitEvent(ctx, "swap");
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export function packToken(ctx: Ctx, n: number): number {
    events.emitEvent(ctx, "start");
    util.mark(ctx, n);
    util.emitEventBatch(ctx, n);
    util.tryEmitEvent(ctx, n);
    const msg1 = "events.emitEvent(ctx)";
    return n + 1;
}

export class Holder {
    applyBatch(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        audit.emitEvent(ctx, "stop");
        return n + 1;
    }
}
