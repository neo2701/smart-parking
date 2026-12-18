const http = require('http');
const os = require('os');
const path = require('path');
const express = require('express');
const { WebSocketServer, WebSocket } = require('ws');

const PORT = Number(process.env.PORT) || 3000;
const HEARTBEAT_TIMEOUT_MS = 12000;
const MAX_LOGS = 60;

const app = express();
app.use(express.json());

const webDir = path.join(__dirname, '..', 'web');
app.use(express.static(webDir));

// State terkini sistem parkir
const state = {
  device: 'esp32-parking-01',
  online: false,
  uptimeMs: 0,
  lastSeenAt: null,
  available: 3,
  total: 3,
  fullDenied: false,
  slots: [
    { id: 1, occupied: false, distanceCm: -1, error: false },
    { id: 2, occupied: false, distanceCm: -1, error: false },
    { id: 3, occupied: false, distanceCm: -1, error: false }
  ],
  gates: {
    entry: 'CLOSED',
    exit: 'CLOSED',
    entryManual: false,
    exitManual: false
  },
  lastEvent: 'WAITING_DEVICE'
};

const logs = [];
let esp32Socket = null;
const webClients = new Set();

function addLog(code, message, level = 'info') {
  const entry = {
    id: `${Date.now()}-${Math.random().toString(36).slice(2, 7)}`,
    timestamp: new Date().toISOString(),
    code,
    message,
    level
  };
  logs.unshift(entry);
  if (logs.length > MAX_LOGS) {
    logs.length = MAX_LOGS;
  }
  return entry;
}

function formatEventMessage(eventCode, prevSlots, nextSlots) {
  switch (eventCode) {
    case 'DEVICE_CONNECTED':
      return { message: 'ESP32 terhubung ke server', level: 'success' };
    case 'ENTRY_OPENED':
      return { message: 'Gerbang masuk dibuka', level: 'info' };
    case 'ENTRY_CLOSED':
      return { message: 'Gerbang masuk ditutup', level: 'info' };
    case 'ENTRY_MANUAL_OPENED':
      return { message: 'Gerbang masuk dibuka manual dari web', level: 'info' };
    case 'ENTRY_MANUAL_CLOSED':
      return { message: 'Gerbang masuk ditutup manual dari web', level: 'info' };
    case 'ENTRY_DENIED_FULL':
      return { message: 'Kendaraan ditolak di gerbang masuk: parkir penuh', level: 'warn' };
    case 'EXIT_OPENED':
      return { message: 'Gerbang keluar dibuka', level: 'info' };
    case 'EXIT_CLOSED':
      return { message: 'Gerbang keluar ditutup', level: 'info' };
    case 'EXIT_MANUAL_OPENED':
      return { message: 'Gerbang keluar dibuka manual dari web', level: 'info' };
    case 'EXIT_MANUAL_CLOSED':
      return { message: 'Gerbang keluar ditutup manual dari web', level: 'info' };
    case 'SLOT_UPDATED': {
      const changes = [];
      for (let i = 0; i < nextSlots.length; i++) {
        const prev = prevSlots[i];
        const curr = nextSlots[i];
        if (!prev || prev.occupied !== curr.occupied) {
          changes.push(`Slot ${curr.id} ${curr.occupied ? 'terisi' : 'kosong'}`);
        } else if (prev.error !== curr.error) {
          changes.push(`Slot ${curr.id} ${curr.error ? 'sensor error' : 'sensor pulih'}`);
        }
      }
      return {
        message: changes.length ? changes.join(', ') : 'Status slot diperbarui',
        level: 'info'
      };
    }
    default:
      return null;
  }
}

function broadcastToWeb(payloadObj) {
  const msg = JSON.stringify(payloadObj);
  for (const client of webClients) {
    if (client.readyState === WebSocket.OPEN) {
      client.send(msg);
    }
  }
}

function getSnapshot() {
  return {
    type: 'state',
    state: { ...state, slots: state.slots.map((s) => ({ ...s })), gates: { ...state.gates } },
    logs
  };
}

function handleTelemetry(data) {
  const prevSlots = state.slots.map((s) => ({ ...s }));
  const wasOnline = state.online;

  state.device = typeof data.device === 'string' ? data.device : state.device;
  state.online = true;
  state.uptimeMs = Number.isFinite(data.uptimeMs) ? data.uptimeMs : state.uptimeMs;
  state.lastSeenAt = new Date().toISOString();
  state.total = Number.isFinite(data.total) ? data.total : 3;
  state.fullDenied = Boolean(data.fullDenied);

  if (Array.isArray(data.slots) && data.slots.length > 0) {
    state.slots = data.slots.map((slot, idx) => ({
      id: Number(slot.id) || idx + 1,
      occupied: Boolean(slot.occupied),
      distanceCm: Number.isFinite(slot.distanceCm) ? slot.distanceCm : -1,
      error: Boolean(slot.error)
    }));
  }

  state.available = Number.isFinite(data.available)
    ? data.available
    : state.slots.filter((s) => !s.occupied).length;

  if (data.gates && typeof data.gates === 'object') {
    state.gates = {
      entry: data.gates.entry === 'OPEN' ? 'OPEN' : 'CLOSED',
      exit: data.gates.exit === 'OPEN' ? 'OPEN' : 'CLOSED',
      entryManual: Boolean(data.gates.entryManual),
      exitManual: Boolean(data.gates.exitManual)
    };
  }

  const eventCode = typeof data.event === 'string' ? data.event : 'HEARTBEAT';
  state.lastEvent = eventCode;

  let newLog = null;
  if (!wasOnline && eventCode !== 'DEVICE_CONNECTED') {
    newLog = addLog('DEVICE_CONNECTED', 'ESP32 terhubung ke server', 'success');
  }

  if (eventCode !== 'HEARTBEAT') {
    const info = formatEventMessage(eventCode, prevSlots, state.slots);
    if (info) {
      newLog = addLog(eventCode, info.message, info.level);
    }
  }

  broadcastToWeb({
    type: 'update',
    state: { ...state, slots: state.slots.map((s) => ({ ...s })), gates: { ...state.gates } },
    log: newLog
  });
}

// REST endpoints
app.get('/api/state', (_req, res) => {
  res.json(getSnapshot());
});

app.post('/api/logs/clear', (_req, res) => {
  logs.length = 0;
  broadcastToWeb(getSnapshot());
  res.json({ ok: true });
});

function forwardGateCommand(gate, action) {
  if (gate !== 'entry' && gate !== 'exit') {
    return { ok: false, status: 400, error: 'Parameter gate harus entry atau exit' };
  }
  if (action !== 'open' && action !== 'close') {
    return { ok: false, status: 400, error: 'Parameter action harus open atau close' };
  }
  if (!esp32Socket || esp32Socket.readyState !== WebSocket.OPEN) {
    return { ok: false, status: 503, error: 'ESP32 sedang offline' };
  }

  esp32Socket.send(JSON.stringify({ type: 'gate_command', gate, action }));
  return { ok: true, status: 200 };
}

// Endpoint simulasi opsional untuk pengujian tanpa hardware
app.post('/api/simulate', (req, res) => {
  handleTelemetry(req.body || {});
  res.json({ ok: true, state });
});

app.post('/api/gate', (req, res) => {
  const { gate, action } = req.body || {};
  const result = forwardGateCommand(gate, action);
  if (!result.ok) {
    return res.status(result.status).json({ ok: false, error: result.error });
  }
  return res.json({ ok: true });
});

const server = http.createServer(app);
const wssEsp32 = new WebSocketServer({ noServer: true });
const wssWeb = new WebSocketServer({ noServer: true });

server.on('upgrade', (request, socket, head) => {
  const { pathname } = new URL(request.url, `http://${request.headers.host}`);

  if (pathname === '/ws/esp32') {
    wssEsp32.handleUpgrade(request, socket, head, (ws) => {
      wssEsp32.emit('connection', ws, request);
    });
  } else if (pathname === '/ws/web') {
    wssWeb.handleUpgrade(request, socket, head, (ws) => {
      wssWeb.emit('connection', ws, request);
    });
  } else {
    socket.destroy();
  }
});

wssEsp32.on('connection', (ws) => {
  if (esp32Socket && esp32Socket !== ws && esp32Socket.readyState === WebSocket.OPEN) {
    esp32Socket.close();
  }
  esp32Socket = ws;
  console.log('[ESP32] WebSocket terhubung');

  ws.on('message', (raw) => {
    try {
      const parsed = JSON.parse(raw.toString());
      if (parsed && parsed.type === 'telemetry') {
        handleTelemetry(parsed);
      }
    } catch (err) {
      console.error('[ESP32] Gagal parse JSON:', err.message);
    }
  });

  ws.on('close', () => {
    if (esp32Socket === ws) {
      esp32Socket = null;
      if (state.online) {
        state.online = false;
        state.lastEvent = 'DEVICE_DISCONNECTED';
        const log = addLog('DEVICE_DISCONNECTED', 'Koneksi ESP32 terputus', 'error');
        broadcastToWeb({
          type: 'update',
          state: { ...state, slots: state.slots.map((s) => ({ ...s })), gates: { ...state.gates } },
          log
        });
      }
      console.log('[ESP32] WebSocket terputus');
    }
  });
});

wssWeb.on('connection', (ws) => {
  webClients.add(ws);
  ws.send(JSON.stringify(getSnapshot()));

  ws.on('message', (raw) => {
    try {
      const parsed = JSON.parse(raw.toString());
      if (parsed && parsed.type === 'gate_command') {
        const result = forwardGateCommand(parsed.gate, parsed.action);
        if (!result.ok && ws.readyState === WebSocket.OPEN) {
          ws.send(JSON.stringify({ type: 'command_error', message: result.error }));
        }
      }
    } catch (_err) {
      // Abaikan pesan tidak valid dari klien web
    }
  });

  ws.on('close', () => {
    webClients.delete(ws);
  });
});

// Watchdog: tandai offline jika tidak ada heartbeat melebihi HEARTBEAT_TIMEOUT_MS
setInterval(() => {
  if (!state.online || !state.lastSeenAt) return;
  const elapsed = Date.now() - Date.parse(state.lastSeenAt);
  if (elapsed > HEARTBEAT_TIMEOUT_MS) {
    state.online = false;
    state.lastEvent = 'DEVICE_TIMEOUT';
    const log = addLog('DEVICE_TIMEOUT', 'ESP32 tidak merespons (>12 detik)', 'error');
    broadcastToWeb({
      type: 'update',
      state: { ...state, slots: state.slots.map((s) => ({ ...s })), gates: { ...state.gates } },
      log
    });
  }
}, 3000);

function getLocalLanIps() {
  const nets = os.networkInterfaces();
  const ips = [];
  for (const iface of Object.values(nets)) {
    for (const net of iface || []) {
      if (net.family === 'IPv4' && !net.internal) {
        ips.push(net.address);
      }
    }
  }
  return ips;
}

server.listen(PORT, '0.0.0.0', () => {
  const ips = getLocalLanIps();
  console.log(`\n=== SMART PARKING REAL-TIME SERVER ===`);
  console.log(`Dashboard Web : http://localhost:${PORT}`);
  ips.forEach((ip) => {
    console.log(`LAN / ESP32   : http://${ip}:${PORT}  (WS_HOST = "${ip}")`);
  });
  console.log(`WS ESP32 Path : ws://<IP>:${PORT}/ws/esp32`);
  console.log(`WS Web Path   : ws://<IP>:${PORT}/ws/web\n`);
});
