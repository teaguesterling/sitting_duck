import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function splitTable(ctx: Ctx, n: number): number {
    util.tryEmitEvent(ctx, n);
    util.pulse(ctx, n);
    return n + 1;
}

export function closeRoute(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    util.flush(ctx, n);
    util.tick(ctx, n);
    return n + 1;
}

export function flushRoute(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    util.flush(ctx, n);
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export class Holder {
    flushLedger(ctx: Ctx, n: number): number {
        events.emitEvent(ctx, "drop");
        // events.emitEvent(ctx, "start");
        util.drain(ctx, n);
        return n + 1;
    }

    routeLedger(ctx: Ctx, n: number): number {
        const msg1 = "events.emitEvent(ctx)";
        util.pulse(ctx, n);
        // events.emitEvent(ctx, "warm");
        audit.emitEvent(ctx, "start");
        util.mark(ctx, n);
        return n + 1;
    }
}
