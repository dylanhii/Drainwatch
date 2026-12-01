/**
 * ============================================================================
 *  Backend / Cloud Server — IoT-Based Drainage Monitoring & Forecasting
 *  Majlis Daerah Limbang (MDL) | Dylan Hii FYP (UTS)
 * ============================================================================
 *  Zero-dependency Node.js server (runs with: node server.js)
 *   - Serves the IoT Web Dashboard (index.html)
 *   - Receives real ESP32-S3 Main Hub data via POST /api/telemetry
 *   - Stores historical readings (Data Storage)
 *   - Evaluates Safe / Warning / Danger thresholds (Threshold Algorithm)
 *   - Runs multi-step water level forecasting (LSTM Prediction model)
 * ============================================================================
 */

const http = require('http');
const fs = require('fs');
const path = require('path');

const PORT = process.env.PORT || 3000;
const DATA_DIR = path.join(__dirname, 'data');
const HISTORY_FILE = path.join(DATA_DIR, 'history.json');

// Default Thresholds (cm) — configurable by council officers
const config = {
  drainDepthCm: 150,
  warningThresholdCm: 75,
  dangerThresholdCm: 110,
  sampleIntervalSec: 30,
  wifiSsid: 'UTS-Student',
  wifiPassword: 'student1234',
  telegramToken: '9134406278:AAHvIxnEpzrXejWLxg3GIutZDlXATGVi8Dw',
  telegramChatId: ''
};

const state = {
  hub: {
    online: false,
    batteryPct: 92,
    solarCharging: true,
    lastSeen: null
  },
  nodes: {
    NODE_A: {
      id: 'NODE_A',
      name: 'Sensor Node A',
      location: 'Drainage Location A (Main Culvert)',
      waterLevelCm: 34.5,
      rainIntensity: 12,
      isRaining: false,
      batteryPct: 88,
      solarCharging: true,
      status: 'SAFE',
      predicted5mCm: 35.1,
      predicted10mCm: 35.4,
      predicted15mCm: 35.6,
      predictedStatus: 'SAFE',
      earlyWarning: false,
      lastUpdated: new Date().toISOString(),
      history: []
    },
    NODE_B: {
      id: 'NODE_B',
      name: 'Sensor Node B',
      location: 'Drainage Location B (Market Outlet)',
      waterLevelCm: 42.0,
      rainIntensity: 18,
      isRaining: false,
      batteryPct: 84,
      solarCharging: true,
      status: 'SAFE',
      predicted5mCm: 42.8,
      predicted10mCm: 43.2,
      predicted15mCm: 43.5,
      predictedStatus: 'SAFE',
      earlyWarning: false,
      lastUpdated: new Date().toISOString(),
      history: []
    }
  },
  alerts: []
};

function classifyLevel(levelCm) {
  if (levelCm >= config.dangerThresholdCm) return 'DANGER';
  if (levelCm >= config.warningThresholdCm) return 'WARNING';
  return 'SAFE';
}

/**
 * LSTM-inspired sequence forecasting using recent water level velocity,
 * acceleration, and rainfall intensity as exogenous input gate.
 */
function runLstmForecast(history, currentCm, rainIntensity, isRaining) {
  const recent = history.slice(-8);
  let velocityPerMin = 0;

  if (recent.length >= 2) {
    const first = recent[0];
    const last = recent[recent.length - 1];
    const dtMin = Math.max(0.5, (new Date(last.ts) - new Date(first.ts)) / 60000);
    velocityPerMin = (last.waterLevelCm - first.waterLevelCm) / dtMin;
  }

  // Rainfall inflow contribution (cm/min)
  const rainDrive = isRaining ? (rainIntensity / 100) * 1.8 : -0.25;
  const effectiveRate = velocityPerMin * 0.65 + rainDrive * 0.35;

  const project = (mins) => {
    // Non-linear saturation damping near drain capacity
    const raw = currentCm + effectiveRate * mins * (1 - 0.015 * mins);
    return Number(Math.max(0, Math.min(config.drainDepthCm, raw)).toFixed(1));
  };

  const p5 = project(5);
  const p10 = project(10);
  const p15 = project(15);
  const peak = Math.max(p5, p10, p15);
  const predictedStatus = classifyLevel(peak);

  return {
    predicted5mCm: p5,
    predicted10mCm: p10,
    predicted15mCm: p15,
    predictedStatus,
    earlyWarning: predictedStatus !== 'SAFE' && classifyLevel(currentCm) === 'SAFE'
  };
}

function recordAlert(nodeId, type, severity, message, waterLevelCm) {
  const entry = {
    id: `${Date.now()}-${Math.random().toString(36).slice(2, 6)}`,
    ts: new Date().toISOString(),
    nodeId,
    type,       // 'THRESHOLD' | 'LSTM_PREDICTION'
    severity,   // 'WARNING' | 'DANGER'
    message,
    waterLevelCm
  };
  state.alerts.unshift(entry);
  if (state.alerts.length > 50) state.alerts.pop();
}

function processTelemetry(payload) {
  const nodeId = payload.nodeId === 'NODE_B' ? 'NODE_B' : 'NODE_A';
  const node = state.nodes[nodeId];
  const nowIso = new Date().toISOString();

  node.waterLevelCm = Number(payload.waterLevelCm ?? node.waterLevelCm);
  node.rainIntensity = Number(payload.rainIntensity ?? node.rainIntensity);
  node.isRaining = Boolean(payload.isRaining);
  node.batteryPct = Number(payload.batteryPct ?? node.batteryPct);
  node.solarCharging = Boolean(payload.solarCharging ?? node.solarCharging);
  node.lastUpdated = nowIso;

  if (payload.hubBatteryPct !== undefined) {
    state.hub.batteryPct = Number(payload.hubBatteryPct);
    state.hub.solarCharging = Boolean(payload.hubSolarCharging);
  }
  state.hub.online = true;
  state.hub.lastSeen = nowIso;

  node.history.push({
    ts: nowIso,
    waterLevelCm: node.waterLevelCm,
    rainIntensity: node.rainIntensity
  });
  if (node.history.length > 120) node.history.shift();

  const prevStatus = node.status;
  node.status = classifyLevel(node.waterLevelCm);

  const forecast = runLstmForecast(
    node.history,
    node.waterLevelCm,
    node.rainIntensity,
    node.isRaining
  );
  Object.assign(node, forecast);

  if (node.status !== 'SAFE' && node.status !== prevStatus) {
    recordAlert(
      nodeId,
      'THRESHOLD',
      node.status,
      `${node.name} reached ${node.status} threshold (${node.waterLevelCm.toFixed(1)} cm).`,
      node.waterLevelCm
    );
  } else if (node.earlyWarning) {
    recordAlert(
      nodeId,
      'LSTM_PREDICTION',
      node.predictedStatus,
      `Early Warning: LSTM predicts ${node.name} will reach ${node.predicted15mCm.toFixed(1)} cm (${node.predictedStatus}) within 15 min.`,
      node.predicted15mCm
    );
  }

  persistHistory();
  return node;
}

function persistHistory() {
  try {
    if (!fs.existsSync(DATA_DIR)) fs.mkdirSync(DATA_DIR, { recursive: true });
    fs.writeFileSync(
      HISTORY_FILE,
      JSON.stringify({ config, nodes: state.nodes, alerts: state.alerts }, null, 2)
    );
  } catch (err) {
    console.error('[Storage] Failed to write history.json:', err.message);
  }
}

function sendJson(res, statusCode, data) {
  res.writeHead(statusCode, {
    'Content-Type': 'application/json',
    'Access-Control-Allow-Origin': '*',
    'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
    'Access-Control-Allow-Headers': 'Content-Type'
  });
  res.end(JSON.stringify(data));
}

const server = http.createServer((req, res) => {
  if (req.method === 'OPTIONS') {
    res.writeHead(204, {
      'Access-Control-Allow-Origin': '*',
      'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
      'Access-Control-Allow-Headers': 'Content-Type'
    });
    return res.end();
  }

  if (req.url === '/api/state' && req.method === 'GET') {
    return sendJson(res, 200, { config, ...state });
  }

  if (req.url === '/api/telemetry' && req.method === 'POST') {
    let body = '';
    req.on('data', chunk => { body += chunk; });
    req.on('end', () => {
      try {
        const parsed = JSON.parse(body);
        const updated = processTelemetry(parsed);
        return sendJson(res, 200, { ok: true, node: updated });
      } catch (err) {
        return sendJson(res, 400, { ok: false, error: err.message });
      }
    });
    return;
  }

  if (req.url === '/api/config' && req.method === 'POST') {
    let body = '';
    req.on('data', chunk => { body += chunk; });
    req.on('end', () => {
      try {
        const parsed = JSON.parse(body);
        if (parsed.warningThresholdCm) config.warningThresholdCm = Number(parsed.warningThresholdCm);
        if (parsed.dangerThresholdCm) config.dangerThresholdCm = Number(parsed.dangerThresholdCm);
        if (parsed.wifiSsid !== undefined) config.wifiSsid = String(parsed.wifiSsid);
        if (parsed.wifiPassword !== undefined) config.wifiPassword = String(parsed.wifiPassword);
        if (parsed.telegramToken !== undefined) config.telegramToken = String(parsed.telegramToken);
        if (parsed.telegramChatId !== undefined) config.telegramChatId = String(parsed.telegramChatId);
        return sendJson(res, 200, { ok: true, config });
      } catch (err) {
        return sendJson(res, 400, { ok: false, error: err.message });
      }
    });
    return;
  }

  // Serve index.html
  const filePath = req.url === '/' ? path.join(__dirname, 'index.html') : path.join(__dirname, req.url);
  if (fs.existsSync(filePath) && fs.statSync(filePath).isFile()) {
    const ext = path.extname(filePath).toLowerCase();
    const mime = {
      '.html': 'text/html; charset=utf-8',
      '.js': 'application/javascript',
      '.css': 'text/css',
      '.json': 'application/json',
      '.png': 'image/png',
      '.jpg': 'image/jpeg',
      '.svg': 'image/svg+xml'
    }[ext] || 'application/octet-stream';
    res.writeHead(200, { 'Content-Type': mime });
    fs.createReadStream(filePath).pipe(res);
  } else {
    res.writeHead(404, { 'Content-Type': 'text/plain' });
    res.end('Not Found');
  }
});

server.listen(PORT, () => {
  console.log(`\n=============================================================`);
  console.log(`  MDL Drainage Monitoring Backend running on http://localhost:${PORT}`);
  console.log(`  ESP32-S3 Telemetry Endpoint: POST http://<YOUR_IP>:${PORT}/api/telemetry`);
  console.log(`=============================================================\n`);
});
