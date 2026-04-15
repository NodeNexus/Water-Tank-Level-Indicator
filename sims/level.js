// WaterTankLevelIndicator.ino: starts at 20%, stops at 95%, float switch and 20-minute limit as backup.
import { clamp } from '../kit.js';
const START_PCT = 20, STOP_PCT = 95, MAX_MISSES = 3, MAX_RUN_MS = 1200000;

export default {
  speed: 60,
  note: 'Time runs 60 times faster here. Take away the water supply and the pump gives up after 20 minutes.',
  controls: [
    { type: 'range', id: 'use', label: 'Water being used', min: 0, max: 12, step: 0.5, value: 6, unit: '% a minute' },
    { type: 'switch', id: 'supply', label: 'Water supply', value: true },
    { type: 'switch', id: 'sensor', label: 'Level sensor connected', value: true },
    { type: 'range', id: 'error', label: 'Level sensor reads too low by', min: 0, max: 30, value: 0, unit: '%' },
  ],
  create: () => ({ water: 38, level: NaN, floatFull: false, pump: false, auto: true, timedOut: false, startedAt: 0, reason: 'Starting up.', misses: 0, nextCheck: 0, now: 0 }),
  step(s, c, dt, now) {
    s.now = now;
    s.water = clamp(s.water + dt / 60 * ((s.pump && c.supply ? 20 : 0) - c.use), 0, 104);
    if (now < s.nextCheck) return;
    s.nextCheck = now + 500;
    if (c.sensor) {
      s.misses = 0;
      const reading = clamp(s.water - c.error, 0, 100);
      s.level = Number.isNaN(s.level) ? reading : s.level + (reading - s.level) * 0.4;
    } else if (++s.misses >= MAX_MISSES) { s.misses = MAX_MISSES; s.level = NaN; }
    s.floatFull = s.water >= 98;
    if (s.pump && now - s.startedAt >= MAX_RUN_MS) s.timedOut = true;
    const why = blocked(s);
    if (why) setPump(s, false, why);
    else if (s.auto && !s.pump && s.level <= START_PCT) setPump(s, true, 'Filling: the level was low.');
    else if (s.auto && !s.pump) s.reason = 'Waiting for the level to drop.';
    else if (!s.auto && !s.pump) s.reason = 'Manual mode.';
  },
  get: {
    '/api/state': (s) => ({ level: s.level, floatFull: s.floatFull, pump: s.pump, auto: s.auto, reason: s.reason, startAt: START_PCT, stopAt: STOP_PCT }),
  },
  post: {
    '/api/mode': (s, c, { mode }) => {
      if (mode !== 'auto' && mode !== 'manual') return [400, 'Send mode=auto or mode=manual.'];
      s.auto = mode === 'auto';
      s.timedOut = false;
      if (!s.auto) setPump(s, false, 'Manual mode.');
      return 'Saved.';
    },
    '/api/pump': (s, c, { state }) => {
      if (s.auto) return [409, 'Switch to manual mode first.'];
      if (state === 'on' && blocked(s)) return [409, blocked(s)];
      setPump(s, state === 'on', state === 'on' ? 'Started by hand.' : 'Manual mode.');
      return state === 'on' ? 'Pump started.' : 'Pump stopped.';
    },
  },
  outputs: (s) => [['Pump relay', s.pump], ['Float switch', s.floatFull ? 'tank full' : 'room left']],
};

function blocked(s) {
  if (s.floatFull) return 'Stopped: the float switch says the tank is full.';
  if (Number.isNaN(s.level)) return 'Stopped: the level sensor is not answering.';
  if (s.level >= STOP_PCT) return 'Stopped: the tank is full.';
  if (s.timedOut) return 'Stopped: it ran for 20 minutes without filling. Check the supply, then change the mode to reset.';
  return null;
}

function setPump(s, on, reason) {
  if (on && !s.pump) s.startedAt = s.now;
  s.pump = on;
  s.reason = reason;
}
