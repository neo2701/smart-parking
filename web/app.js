const iotBadge = document.getElementById('iot-status-badge');
const iotDot = document.getElementById('iot-status-dot');
const iotText = document.getElementById('iot-status-text');

const streamBadge = document.getElementById('stream-status-badge');
const streamDot = document.getElementById('stream-status-dot');
const streamText = document.getElementById('stream-status-text');

const fullAlertBanner = document.getElementById('full-alert-banner');
const fullAlertCount = document.getElementById('full-alert-count');

const baysGrid = document.getElementById('bays-grid');
const entryGateBadge = document.getElementById('entry-gate-badge');
const entryGateArm = document.getElementById('entry-gate-arm');
const entryGateBtn = document.getElementById('entry-gate-btn');
const exitGateBadge = document.getElementById('exit-gate-badge');
const exitGateArm = document.getElementById('exit-gate-arm');
const exitGateBtn = document.getElementById('exit-gate-btn');

let activeSocket = null;
let latestState = null;

const deviceIdEl = document.getElementById('telemetry-device-id');
const uptimeEl = document.getElementById('telemetry-uptime');
const lastUpdateEl = document.getElementById('telemetry-last-update');

const capacityCountEl = document.getElementById('capacity-count');
const capacityBarEl = document.getElementById('capacity-bar');

const clearLogBtn = document.getElementById('clear-log-btn');
const activityLogList = document.getElementById('activity-log-list');
const activityLogEmpty = document.getElementById('activity-log-empty');
const espEndpointHint = document.getElementById('esp-endpoint-hint');

const wsProtocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
espEndpointHint.textContent = `${wsProtocol}//${window.location.host}/ws/esp32`;

const CAR_SVG = `
  <svg class="w-12 h-16 sm:w-20 sm:h-32" viewBox="0 0 80 130" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
    <rect x="14" y="8" width="52" height="114" rx="16" fill="#7D8580"></rect>
    <path d="M20 38C20 32 25 28 31 28H49C55 28 60 32 60 38L57 54H23L20 38Z" fill="#252826"></path>
    <rect x="22" y="56" width="36" height="34" rx="6" fill="#636B66"></rect>
    <path d="M23 92H57L59 104C59 108 55 112 49 112H31C25 112 21 108 21 104L23 92Z" fill="#252826"></path>
    <rect x="18" y="10" width="10" height="4" rx="2" fill="#EAECE9"></rect>
    <rect x="52" y="10" width="10" height="4" rx="2" fill="#EAECE9"></rect>
    <rect x="18" y="116" width="10" height="4" rx="2" fill="#D47A72"></rect>
    <rect x="52" y="116" width="10" height="4" rx="2" fill="#D47A72"></rect>
  </svg>
`;

const AVAILABLE_VISUAL = `
  <div class="w-10 h-14 sm:w-16 sm:h-24 rounded-sm border border-dashed border-success/60 flex items-center justify-center bg-success-container/30">
    <span class="material-symbols-outlined text-success text-[18px]" aria-hidden="true">directions_car</span>
  </div>
`;

const ERROR_VISUAL = `
  <div class="w-10 h-14 sm:w-16 sm:h-24 rounded-sm border border-dashed border-dark-error/50 flex items-center justify-center bg-dark-error-container/40">
    <span class="material-symbols-outlined text-dark-error text-[18px]" aria-hidden="true">sensors_off</span>
  </div>
`;

const slotElements = new Map();

function createBayElement(slot) {
  const card = document.createElement('div');
  card.innerHTML = `
    <div class="flex flex-col sm:flex-row sm:items-center justify-between gap-1 sm:gap-2">
      <span class="font-title text-label-md sm:text-title-md text-dark-on-surface">Slot ${slot.id}</span>
      <span data-role="badge" class="self-start px-2 py-0.5 sm:py-1 rounded-sm font-label text-label-sm">Tersedia</span>
    </div>

    <div class="hidden sm:flex items-center justify-center gap-2" aria-hidden="true">
      <span class="w-2 h-2 rounded-full border border-dark-outline"></span>
      <span class="w-6 h-1 rounded-full bg-dark-outline-variant"></span>
      <span class="w-2 h-2 rounded-full border border-dark-outline"></span>
    </div>

    <div data-role="visual" class="flex-1 flex items-center justify-center py-1 sm:py-2"></div>

    <div class="flex items-center justify-between pt-1.5 sm:pt-2 border-t border-dark-outline-variant">
      <span class="hidden sm:inline font-label text-label-sm text-dark-on-surface-variant">Ultrasonik</span>
      <span data-role="dist" class="font-mono text-mono-sm sm:text-mono-md text-dark-on-surface tabular-nums">-- cm</span>
    </div>
  `;
  return card;
}

function updateBayElement(card, slot) {
  const badge = card.querySelector('[data-role="badge"]');
  const visual = card.querySelector('[data-role="visual"]');
  const distEl = card.querySelector('[data-role="dist"]');

  const nextState = slot.error ? 'error' : (slot.occupied ? 'occupied' : 'free');
  const prevState = card.dataset.state;

  distEl.textContent = slot.distanceCm >= 0 ? `${slot.distanceCm} cm` : '-- cm';

  if (prevState === nextState) return;
  card.dataset.state = nextState;

  if (nextState === 'occupied') {
    card.className = 'bg-dark-surface-container rounded-sm p-2.5 sm:p-gutter-md border border-dark-primary/60 flex flex-col justify-between gap-2 sm:gap-gutter-md min-h-[160px] sm:min-h-[240px] transition-colors duration-state-change';
    badge.className = 'self-start px-2 py-0.5 sm:py-1 rounded-sm bg-dark-primary-tint text-dark-on-primary-tint font-label text-label-sm';
    badge.textContent = 'Terisi';
    visual.innerHTML = CAR_SVG;
  } else if (nextState === 'error') {
    card.className = 'bg-dark-surface-container rounded-sm p-2.5 sm:p-gutter-md border border-dark-error/50 flex flex-col justify-between gap-2 sm:gap-gutter-md min-h-[160px] sm:min-h-[240px] transition-colors duration-state-change';
    badge.className = 'self-start px-2 py-0.5 sm:py-1 rounded-sm bg-dark-error-container text-dark-on-error-container font-label text-label-sm';
    badge.textContent = 'Sensor Error';
    visual.innerHTML = ERROR_VISUAL;
  } else {
    card.className = 'bg-dark-surface-container rounded-sm p-2.5 sm:p-gutter-md border border-dark-outline-variant flex flex-col justify-between gap-2 sm:gap-gutter-md min-h-[160px] sm:min-h-[240px] transition-colors duration-state-change';
    badge.className = 'self-start px-2 py-0.5 sm:py-1 rounded-sm bg-success-container text-on-success-container font-label text-label-sm';
    badge.textContent = 'Tersedia';
    visual.innerHTML = AVAILABLE_VISUAL;
  }
}

function renderSlots(slots) {
  for (const slot of slots) {
    let card = slotElements.get(slot.id);
    if (!card) {
      card = createBayElement(slot);
      slotElements.set(slot.id, card);
      baysGrid.appendChild(card);
    }
    updateBayElement(card, slot);
  }
}

function formatDuration(ms) {
  if (!Number.isFinite(ms) || ms <= 0) return '--:--:--';
  const totalSec = Math.floor(ms / 1000);
  const h = Math.floor(totalSec / 3600);
  const m = Math.floor((totalSec % 3600) / 60);
  const s = totalSec % 60;
  const pad = (n) => String(n).padStart(2, '0');
  return `${pad(h)}:${pad(m)}:${pad(s)}`;
}

function formatClock(isoString) {
  if (!isoString) return '--:--:--';
  const date = new Date(isoString);
  if (Number.isNaN(date.getTime())) return '--:--:--';
  return date.toLocaleTimeString('id-ID', {
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit',
    hour12: false
  });
}

function setIotStatus(state) {
  if (state.online) {
    iotBadge.className = 'inline-flex items-center gap-2 px-2 py-1 rounded-sm bg-success-container text-on-success-container transition-colors duration-state-change ease-state-change';
    iotDot.className = 'w-2 h-2 rounded-full bg-success';
    iotText.textContent = 'Connected';
  } else if (state.lastSeenAt) {
    iotBadge.className = 'inline-flex items-center gap-2 px-2 py-1 rounded-sm bg-dark-error-container text-dark-on-error-container transition-colors duration-state-change ease-state-change';
    iotDot.className = 'w-2 h-2 rounded-full bg-dark-error';
    iotText.textContent = 'Offline';
  } else {
    iotBadge.className = 'inline-flex items-center gap-2 px-2 py-1 rounded-sm bg-warning-container text-on-warning-container transition-colors duration-state-change ease-state-change';
    iotDot.className = 'w-2 h-2 rounded-full bg-warning';
    iotText.textContent = 'Menunggu';
  }
}

function setStreamStatus(status) {
  if (status === 'connected') {
    streamBadge.className = 'inline-flex items-center gap-2 px-2 py-1 rounded-sm bg-dark-surface-container text-dark-on-surface transition-colors duration-state-change ease-state-change';
    streamDot.className = 'w-2 h-2 rounded-full bg-dark-primary';
    streamText.textContent = 'Live';
  } else if (status === 'connecting') {
    streamBadge.className = 'inline-flex items-center gap-2 px-2 py-1 rounded-sm bg-warning-container text-on-warning-container transition-colors duration-state-change ease-state-change';
    streamDot.className = 'w-2 h-2 rounded-full bg-warning';
    streamText.textContent = 'Menghubungkan';
  } else {
    streamBadge.className = 'inline-flex items-center gap-2 px-2 py-1 rounded-sm bg-dark-error-container text-dark-on-error-container transition-colors duration-state-change ease-state-change';
    streamDot.className = 'w-2 h-2 rounded-full bg-dark-error';
    streamText.textContent = 'Terputus';
  }
}

function updateSingleGate(isOpen, isManual, isDenied, badgeEl, armEl, btnEl, espOnline) {
  if (isOpen) {
    badgeEl.className = 'inline-flex items-center mt-1 px-2 py-1 rounded-sm bg-success-container text-on-success-container font-label text-label-sm';
    badgeEl.textContent = isManual ? 'Terbuka (Manual)' : 'Terbuka';
    armEl.className = 'w-12 h-2 rounded-full bg-success transition-transform duration-gate-arm ease-gate-arm origin-left';
    armEl.style.transform = 'rotate(-36deg)';
  } else if (isDenied) {
    badgeEl.className = 'inline-flex items-center mt-1 px-2 py-1 rounded-sm bg-dark-error-container text-dark-on-error-container font-label text-label-sm';
    badgeEl.textContent = 'Ditolak (Penuh)';
    armEl.className = 'w-12 h-2 rounded-full bg-dark-error transition-transform duration-gate-arm ease-gate-arm origin-left';
    armEl.style.transform = 'rotate(0deg)';
  } else {
    badgeEl.className = 'inline-flex items-center mt-1 px-2 py-1 rounded-sm bg-warning-container text-on-warning-container font-label text-label-sm';
    badgeEl.textContent = 'Tertutup';
    armEl.className = 'w-12 h-2 rounded-full bg-warning transition-transform duration-gate-arm ease-gate-arm origin-left';
    armEl.style.transform = 'rotate(0deg)';
  }

  btnEl.disabled = !espOnline;
  btnEl.title = espOnline ? '' : 'ESP32 sedang offline';
  const iconEl = btnEl.querySelector('.material-symbols-outlined');
  const labelEl = btnEl.querySelector('[data-role="btn-label"]');

  if (isOpen) {
    btnEl.className = 'inline-flex items-center gap-1.5 px-3 py-1 rounded-sm bg-warning-container text-on-warning-container border border-warning/40 hover:brightness-110 font-label text-label-md transition-all duration-state-change ease-state-change disabled:opacity-40 disabled:cursor-not-allowed';
    iconEl.textContent = 'lock';
    labelEl.textContent = 'Tutup';
  } else {
    btnEl.className = 'inline-flex items-center gap-1.5 px-3 py-1 rounded-sm bg-dark-primary-container text-dark-on-primary-container border border-dark-primary/40 hover:brightness-110 font-label text-label-md transition-all duration-state-change ease-state-change disabled:opacity-40 disabled:cursor-not-allowed';
    iconEl.textContent = 'lock_open';
    labelEl.textContent = 'Buka';
  }
}

function renderGates(gates, fullDenied, espOnline) {
  const entryOpen = Boolean(gates && gates.entry === 'OPEN');
  const exitOpen = Boolean(gates && gates.exit === 'OPEN');
  const entryManual = Boolean(gates && gates.entryManual);
  const exitManual = Boolean(gates && gates.exitManual);

  updateSingleGate(entryOpen, entryManual, Boolean(fullDenied), entryGateBadge, entryGateArm, entryGateBtn, espOnline);
  updateSingleGate(exitOpen, exitManual, false, exitGateBadge, exitGateArm, exitGateBtn, espOnline);
}

function renderState(state) {
  if (!state) return;
  latestState = state;

  setIotStatus(state);

  const total = Number.isFinite(state.total) ? state.total : 3;
  const available = Number.isFinite(state.available) ? state.available : total;
  const occupiedCount = Math.max(0, total - available);
  const occupancyPct = total > 0 ? Math.min(100, Math.round((occupiedCount / total) * 10000) / 100) : 0;

  capacityCountEl.textContent = state.lastSeenAt ? `${available} / ${total}` : `-- / ${total}`;
  capacityBarEl.style.width = state.lastSeenAt ? `${occupancyPct}%` : '0%';
  capacityBarEl.className = available === 0
    ? 'h-full bg-dark-error rounded-full transition-all duration-state-change'
    : 'h-full bg-dark-primary rounded-full transition-all duration-state-change';

  fullAlertBanner.hidden = !state.fullDenied;
  fullAlertCount.textContent = `${available} / ${total} tersedia`;

  renderSlots(state.slots || []);
  renderGates(state.gates, state.fullDenied, Boolean(state.online));

  deviceIdEl.textContent = state.device || 'esp32-parking-01';
  uptimeEl.textContent = state.online ? formatDuration(state.uptimeMs) : '--:--:--';
  lastUpdateEl.textContent = formatClock(state.lastSeenAt);
}

function createLogElement(entry) {
  const li = document.createElement('li');
  let rowBg = 'bg-dark-surface-container';
  let dotColor = 'bg-dark-primary';

  if (entry.level === 'success') {
    dotColor = 'bg-success';
  } else if (entry.level === 'warn') {
    rowBg = 'bg-warning-container/60';
    dotColor = 'bg-warning';
  } else if (entry.level === 'error') {
    rowBg = 'bg-dark-error-container/60';
    dotColor = 'bg-dark-error';
  }

  li.className = `flex items-center gap-gutter-sm p-3 rounded-sm ${rowBg}`;

  const dot = document.createElement('span');
  dot.className = `w-2 h-2 rounded-full ${dotColor} shrink-0`;
  dot.setAttribute('aria-hidden', 'true');

  const body = document.createElement('div');
  body.className = 'flex-1 min-w-0';

  const msg = document.createElement('p');
  msg.className = 'font-body text-body-sm text-dark-on-surface';
  msg.textContent = entry.message;

  const time = document.createElement('span');
  time.className = 'font-mono text-mono-sm text-dark-on-surface-variant tabular-nums';
  time.textContent = formatClock(entry.timestamp);

  body.appendChild(msg);
  body.appendChild(time);
  li.appendChild(dot);
  li.appendChild(body);
  return li;
}

function syncLogVisibility() {
  const hasLogs = activityLogList.children.length > 0;
  activityLogList.hidden = !hasLogs;
  activityLogEmpty.hidden = hasLogs;
}

function renderLogs(entries) {
  activityLogList.innerHTML = '';
  if (Array.isArray(entries)) {
    for (const entry of entries) {
      activityLogList.appendChild(createLogElement(entry));
    }
  }
  syncLogVisibility();
}

function prependLog(entry) {
  if (!entry) return;
  activityLogList.prepend(createLogElement(entry));
  while (activityLogList.children.length > 60) {
    activityLogList.removeChild(activityLogList.lastElementChild);
  }
  syncLogVisibility();
}

function connectWebSocket() {
  setStreamStatus('connecting');
  const socket = new WebSocket(`${wsProtocol}//${window.location.host}/ws/web`);
  activeSocket = socket;

  socket.addEventListener('open', () => {
    setStreamStatus('connected');
  });

  socket.addEventListener('message', (event) => {
    try {
      const payload = JSON.parse(event.data);
      if (payload.type === 'state') {
        renderState(payload.state);
        renderLogs(payload.logs);
      } else if (payload.type === 'update') {
        renderState(payload.state);
        if (payload.log) prependLog(payload.log);
      } else if (payload.type === 'command_error') {
        prependLog({
          timestamp: new Date().toISOString(),
          message: payload.message || 'Gagal mengirim perintah gerbang',
          level: 'error'
        });
      }
    } catch (err) {
      console.error('Gagal memproses pesan WebSocket:', err);
    }
  });

  socket.addEventListener('close', () => {
    if (activeSocket === socket) activeSocket = null;
    setStreamStatus('disconnected');
    setTimeout(connectWebSocket, 2500);
  });

  socket.addEventListener('error', () => {
    socket.close();
  });
}

async function sendGateCommand(gate) {
  if (!latestState || !latestState.online) return;
  const isOpen = latestState.gates && latestState.gates[gate] === 'OPEN';
  const action = isOpen ? 'close' : 'open';

  if (activeSocket && activeSocket.readyState === WebSocket.OPEN) {
    activeSocket.send(JSON.stringify({ type: 'gate_command', gate, action }));
    return;
  }

  try {
    const res = await fetch('/api/gate', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ gate, action })
    });
    if (!res.ok) {
      const data = await res.json().catch(() => ({}));
      prependLog({
        timestamp: new Date().toISOString(),
        message: data.error || 'Gagal mengirim perintah gerbang',
        level: 'error'
      });
    }
  } catch (err) {
    console.error('Gagal mengirim perintah gerbang:', err);
  }
}

entryGateBtn.addEventListener('click', () => sendGateCommand('entry'));
exitGateBtn.addEventListener('click', () => sendGateCommand('exit'));

clearLogBtn.addEventListener('click', async () => {
  try {
    await fetch('/api/logs/clear', { method: 'POST' });
    activityLogList.innerHTML = '';
    syncLogVisibility();
  } catch (err) {
    console.error('Gagal membersihkan log:', err);
  }
});

// Render slot awal sebelum menerima data dari server
renderSlots([
  { id: 1, occupied: false, distanceCm: -1, error: false },
  { id: 2, occupied: false, distanceCm: -1, error: false },
  { id: 3, occupied: false, distanceCm: -1, error: false }
]);

connectWebSocket();
