const MAX_POINTS = 20;

let ws = null;
let reconnectTimer = null;

let tempChart = null;
let humiChart = null;
let chartsEnabled = false;

let labels = [];
let tempSeries = [];
let humiSeries = [];

let isManualMode = false;

const ids = {
  wsStatus: "wsStatus",
  wifiStatus: "wifiStatus",
  mqttStatus: "mqttStatus",
  timeStatus: "timeStatus",

  temperature: "temperature",
  humidity: "humidity",
  tempHint: "tempHint",
  systemState: "systemState",
  aiResult: "aiResult",
  anomalyScore: "anomalyScore",
  actuatorState: "actuatorState",

  rssi: "rssi",
  freeHeap: "freeHeap",
  ipAddress: "ipAddress",

  statusWifi: "statusWifi",
  statusMqtt: "statusMqtt",
  lastTelemetry: "lastTelemetry",
  nodeRole: "nodeRole",

  nodeRoleDiag: "nodeRoleDiag",
  connectionState: "connectionState",
  rssiDiag: "rssiDiag",
  localIp: "localIp",
  freeHeapDiag: "freeHeapDiag",
  chipTemp: "chipTemp",
  mqttServer: "mqttServer",
  lastTelemetryDiag: "lastTelemetryDiag",
  littlefsUsed: "littlefsUsed",
  littlefsTotal: "littlefsTotal",
  littlefsUsage: "littlefsUsage",
  jsonPreview: "jsonPreview",

  logBox: "logBox",
  historyBox: "historyBox",

  trafficRed: "trafficRed",
  trafficYellow: "trafficYellow",
  trafficGreen: "trafficGreen",

  predictedTemp1h: "predictedTemp1h",
  predictedHumi1h: "predictedHumi1h",
  forecastRisk: "forecastRisk",
  recommendation: "recommendation",
  autoAction: "autoAction",
  earlyWarning: "earlyWarning",
  forecastStatus: "forecastStatus",
  currentStatus: "currentStatus",
};

function el(id) {
  return document.getElementById(id);
}

function safeSetText(id, value) {
  const node = el(id);
  if (node) node.textContent = value;
}

function safeSetAny(idList, value) {
  idList.forEach((id) => safeSetText(id, value));
}

function formatNumber(value, digits = 1, fallback = "--") {
  const number = Number(value);
  return Number.isFinite(number) ? number.toFixed(digits) : fallback;
}

function addLog(message) {
  const box = el(ids.logBox);
  if (!box) return;

  const item = document.createElement("div");
  item.className = "log-item";
  item.textContent = `[${new Date().toLocaleTimeString()}] ${message}`;

  box.prepend(item);

  while (box.children.length > 60) {
    box.removeChild(box.lastChild);
  }
}

function addHistory(message) {
  const box = el(ids.historyBox);
  if (!box) return;

  const item = document.createElement("div");
  item.className = "history-item";
  item.textContent = `[${new Date().toLocaleTimeString()}] ${message}`;

  box.prepend(item);

  while (box.children.length > 40) {
    box.removeChild(box.lastChild);
  }
}

function showToast(message, type = "info") {
  let container = el("toastContainer");

  if (!container) {
    container = document.createElement("div");
    container.id = "toastContainer";
    container.style.position = "fixed";
    container.style.top = "18px";
    container.style.right = "18px";
    container.style.zIndex = "9999";
    container.style.display = "grid";
    container.style.gap = "10px";
    document.body.appendChild(container);
  }

  const toast = document.createElement("div");
  toast.textContent = message;
  toast.style.padding = "12px 16px";
  toast.style.borderRadius = "14px";
  toast.style.fontWeight = "700";
  toast.style.fontSize = "14px";
  toast.style.boxShadow = "0 12px 35px rgba(15, 23, 42, 0.18)";
  toast.style.border = "1px solid rgba(15, 23, 42, 0.08)";
  toast.style.transition = "0.25s ease";

  if (type === "error") {
    toast.style.background = "#fee2e2";
    toast.style.color = "#991b1b";
  } else if (type === "warning") {
    toast.style.background = "#fef3c7";
    toast.style.color = "#92400e";
  } else {
    toast.style.background = "#dcfce7";
    toast.style.color = "#166534";
  }

  container.prepend(toast);

  setTimeout(() => {
    toast.style.opacity = "0";
    toast.style.transform = "translateY(-6px)";
    setTimeout(() => toast.remove(), 260);
  }, 2600);
}

function setPill(element, connectedText, disconnectedText, connected) {
  if (!element) return;

  element.textContent = connected ? connectedText : disconnectedText;
  element.classList.toggle("connected", connected);
  element.classList.toggle("disconnected", !connected);
}

function setStateBadge(element, state) {
  if (!element) return;

  const normalized = String(state ?? "NORMAL").toUpperCase();
  element.textContent = normalized;
  element.className = "state-badge";

  if (
    normalized.includes("EXTREME") ||
    normalized.includes("DANGER") ||
    normalized.includes("CRITICAL") ||
    normalized.includes("RED") ||
    normalized.includes("ANOMALY") ||
    normalized.includes("YES")
  ) {
    element.classList.add("critical");
  } else if (
    normalized.includes("WARNING") ||
    normalized.includes("YELLOW") ||
    normalized.includes("WARMUP") ||
    normalized.includes("COLLECT")
  ) {
    element.classList.add("warning");
  } else if (normalized.includes("AUTO")) {
    element.classList.add("auto");
  } else {
    element.classList.add("normal");
  }
}

function inferSystemState(temp) {
  if (temp >= 60) return "CRITICAL";
  if (temp >= 30) return "WARNING";
  return "NORMAL";
}

function normalizeTrafficState(state) {
  const normalized = String(state ?? "AUTO").toUpperCase();

  if (normalized === "SAFE" || normalized === "NORMAL") return "GREEN";
  if (normalized === "WARNING" || normalized === "WARMUP") return "YELLOW";
  if (
    normalized === "DANGER" ||
    normalized === "EXTREME" ||
    normalized === "CRITICAL"
  ) {
    return "RED";
  }

  return normalized;
}

function setTrafficLightState(state) {
  const normalized = normalizeTrafficState(state);

  const red = el(ids.trafficRed);
  const yellow = el(ids.trafficYellow);
  const green = el(ids.trafficGreen);

  if (red) red.classList.toggle("active", normalized === "RED");
  if (yellow) yellow.classList.toggle("active", normalized === "YELLOW");
  if (green) green.classList.toggle("active", normalized === "GREEN");

  setStateBadge(el(ids.actuatorState), normalized);
}

function createChart(canvasId, label, color) {
  const canvas = el(canvasId);

  if (!canvas || typeof Chart === "undefined") return null;

  const ctx = canvas.getContext("2d");
  if (!ctx) return null;

  return new Chart(ctx, {
    type: "line",
    data: {
      labels,
      datasets: [
        {
          label,
          data: [],
          borderColor: color,
          backgroundColor: color.replace("rgb", "rgba").replace(")", ", 0.12)"),
          fill: true,
          tension: 0.35,
          pointRadius: 2,
          borderWidth: 2,
        },
      ],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      animation: false,
      plugins: {
        legend: {
          display: false,
        },
      },
      scales: {
        x: {
          grid: {
            display: false,
          },
          ticks: {
            color: "#64748b",
            maxRotation: 45,
            minRotation: 0,
          },
        },
        y: {
          beginAtZero: false,
          grid: {
            color: "rgba(15, 23, 42, 0.08)",
          },
          ticks: {
            display: true,
            color: "#64748b",
          },
        },
      },
    },
  });
}

function drawFallbackChart(canvasId, data, color, label) {
  const canvas = el(canvasId);
  if (!canvas || !canvas.getContext) return;

  const ctx = canvas.getContext("2d");
  const width = canvas.clientWidth || 360;
  const height = 260;
  const dpr = window.devicePixelRatio || 1;

  canvas.width = width * dpr;
  canvas.height = height * dpr;
  canvas.style.height = `${height}px`;

  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, width, height);

  ctx.fillStyle = "#f8fbff";
  ctx.fillRect(0, 0, width, height);

  ctx.fillStyle = "#64748b";
  ctx.font = "14px Inter, Arial, sans-serif";
  ctx.fillText(`${label} fallback`, 20, 28);

  const validValues = data.filter((value) => Number.isFinite(value));

  if (validValues.length === 0) {
    ctx.fillText("No chart data available", 20, 58);
    return;
  }

  const max = Math.max(...validValues);
  const min = Math.min(...validValues);
  const range = Math.max(1, max - min);

  const points = data
    .map((value, index) => {
      if (!Number.isFinite(value)) return null;

      const x = 26 + (index / Math.max(data.length - 1, 1)) * (width - 52);
      const y = 45 + ((max - value) / range) * (height - 95);

      return { x, y };
    })
    .filter(Boolean);

  ctx.strokeStyle = "rgba(15, 23, 42, 0.12)";
  ctx.lineWidth = 1;

  for (let i = 0; i < 4; i++) {
    const y = 45 + (i / 3) * (height - 95);
    ctx.beginPath();
    ctx.moveTo(26, y);
    ctx.lineTo(width - 26, y);
    ctx.stroke();
  }

  if (points.length > 1) {
    ctx.strokeStyle = color;
    ctx.lineWidth = 2;
    ctx.beginPath();

    points.forEach((point, index) => {
      if (index === 0) ctx.moveTo(point.x, point.y);
      else ctx.lineTo(point.x, point.y);
    });

    ctx.stroke();
  }

  points.forEach((point) => {
    ctx.fillStyle = color;
    ctx.beginPath();
    ctx.arc(point.x, point.y, 3, 0, Math.PI * 2);
    ctx.fill();
  });
}

function initCharts() {
  if (typeof Chart !== "undefined") {
    tempChart = createChart("tempChart", "Temperature", "rgb(47, 139, 230)");
    humiChart = createChart("humiChart", "Humidity", "rgb(20, 184, 166)");

    if (tempChart && humiChart) {
      chartsEnabled = true;
      return;
    }
  }

  chartsEnabled = false;
  addLog("Chart.js unavailable, fallback chart enabled");

  drawFallbackChart("tempChart", [], "rgb(47, 139, 230)", "Temperature");
  drawFallbackChart("humiChart", [], "rgb(20, 184, 166)", "Humidity");
}

function pushChartData(temp, humi) {
  const timestamp = new Date().toLocaleTimeString();

  labels.push(timestamp);
  tempSeries.push(Number.isFinite(temp) ? temp : null);
  humiSeries.push(Number.isFinite(humi) ? humi : null);

  if (labels.length > MAX_POINTS) labels.shift();
  if (tempSeries.length > MAX_POINTS) tempSeries.shift();
  if (humiSeries.length > MAX_POINTS) humiSeries.shift();

  if (chartsEnabled && tempChart && humiChart) {
    tempChart.data.labels = labels;
    humiChart.data.labels = labels;

    tempChart.data.datasets[0].data = tempSeries;
    humiChart.data.datasets[0].data = humiSeries;

    tempChart.update();
    humiChart.update();
  } else {
    drawFallbackChart("tempChart", tempSeries, "rgb(47, 139, 230)", "Temperature");
    drawFallbackChart("humiChart", humiSeries, "rgb(20, 184, 166)", "Humidity");
  }
}

function updateDiagnostics(data) {
  if (typeof data.nodeRole !== "undefined") {
    safeSetText(ids.nodeRole, data.nodeRole);
    safeSetText(ids.nodeRoleDiag, data.nodeRole);
  }

  if (typeof data.wifiConnected !== "undefined") {
    const connected = !!data.wifiConnected;
    const text = connected ? "Connected" : "Disconnected";

    setPill(el(ids.wifiStatus), "WiFi Connected", "WiFi Disconnected", connected);
    safeSetText(ids.statusWifi, text);
    safeSetText(ids.connectionState, text);
  }

  if (typeof data.mqttConnected !== "undefined") {
    const connected = !!data.mqttConnected;
    const text = connected ? "Connected" : "Disconnected";

    setPill(el(ids.mqttStatus), "MQTT Connected", "MQTT Disconnected", connected);
    safeSetText(ids.statusMqtt, text);
    safeSetText(ids.mqttServer, data.server ?? data.broker ?? "--");
  }

  if (typeof data.rssi !== "undefined") {
    safeSetText(ids.rssi, `${data.rssi}`);
    safeSetText(ids.rssiDiag, `${data.rssi}`);
  }

  if (typeof data.freeHeap !== "undefined") {
    safeSetText(ids.freeHeap, `${data.freeHeap}`);
    safeSetText(ids.freeHeapDiag, `${data.freeHeap}`);
  }

  if (typeof data.ipAddress !== "undefined") {
    safeSetText(ids.ipAddress, data.ipAddress);
    safeSetText(ids.localIp, data.ipAddress);
  }

  if (typeof data.localIp !== "undefined") {
    safeSetText(ids.ipAddress, data.localIp);
    safeSetText(ids.localIp, data.localIp);
  }

  if (typeof data.chipTemp !== "undefined") {
    safeSetText(ids.chipTemp, `${data.chipTemp}`);
  }

  if (typeof data.littlefsUsed !== "undefined") {
    safeSetText(ids.littlefsUsed, `${data.littlefsUsed}`);
  }

  if (typeof data.littlefsTotal !== "undefined") {
    safeSetText(ids.littlefsTotal, `${data.littlefsTotal}`);
  }

  if (
    typeof data.littlefsUsed !== "undefined" &&
    typeof data.littlefsTotal !== "undefined"
  ) {
    const used = Number(data.littlefsUsed);
    const total = Number(data.littlefsTotal);

    if (Number.isFinite(used) && Number.isFinite(total) && total > 0) {
      safeSetText(ids.littlefsUsage, `${((used / total) * 100).toFixed(1)}%`);
    }
  }

  if (typeof data.server !== "undefined") {
    safeSetText(ids.mqttServer, data.server);
  }
}

function updateForecast(data) {
  const predictedTemp =
    data.predictedTemp1h ?? data.predictedTemp ?? data.forecastTemp;

  const predictedHumi =
    data.predictedHumi1h ?? data.predictedHumi ?? data.forecastHumi;

  const risk =
    data.forecastRisk ?? data.risk ?? data.earlyWarningLevel;

  const recommendation =
    data.recommendation ?? data.advice ?? data.actionRecommendation;

  const autoAction =
    data.autoAction ?? data.action ?? data.actuatorAction;

  if (typeof predictedTemp !== "undefined") {
    const value = `${formatNumber(predictedTemp, 1)}\u00B0C`;
    safeSetAny(["predictedTemp1h", "forecastTemp", "predTemp1h"], value);
  }

  if (typeof predictedHumi !== "undefined") {
    const value = `${formatNumber(predictedHumi, 1)}%`;
    safeSetAny(["predictedHumi1h", "forecastHumi", "predHumi1h"], value);
  }

  if (risk) {
    const normalizedRisk = String(risk).toUpperCase();

    setStateBadge(el(ids.forecastRisk), normalizedRisk);
    setStateBadge(el(ids.forecastStatus), normalizedRisk);

    // Tạm dùng luôn card AI Result cũ để hiển thị forecast risk.
    setStateBadge(el(ids.aiResult), normalizedRisk);

    setTrafficLightState(normalizedRisk);

    safeSetAny(["statusRisk", "quickRisk"], normalizedRisk);
  }

  if (typeof data.earlyWarning !== "undefined") {
    const warningText = data.earlyWarning ? "YES" : "NO";

    setStateBadge(el(ids.earlyWarning), warningText);
    safeSetAny(["statusEarlyWarning", "quickEarlyWarning"], warningText);
  }

  if (recommendation) {
    safeSetAny(
      ["recommendation", "forecastRecommendation", "aiRecommendation"],
      recommendation
    );
  }

  if (autoAction) {
    safeSetAny(["autoAction", "forecastAction", "recommendedAction"], autoAction);
    safeSetText(ids.actuatorState, autoAction);
  }

  if (risk || recommendation || autoAction) {
    const msg = recommendation || autoAction || `Forecast risk: ${risk}`;
    addHistory(`TinyML forecast => ${risk ?? "UPDATED"} | ${msg}`);
  }
}

function updateTelemetry(data) {
  const temperature = Number(data.temperature ?? data.temp);
  const humidity = Number(data.humidity ?? data.humi);

  if (Number.isFinite(temperature)) {
    safeSetText(ids.temperature, temperature.toFixed(1));
    safeSetText(
      ids.tempHint,
      temperature >= 30 ? "Temperature warning" : "Temperature stable"
    );
  }

  if (Number.isFinite(humidity)) {
    safeSetText(ids.humidity, humidity.toFixed(1));
  }

  const systemState =
    data.systemState ??
    data.currentState ??
    data.state ??
    (Number.isFinite(temperature) ? inferSystemState(temperature) : "NORMAL");

  if (systemState) {
    setStateBadge(el(ids.systemState), systemState);
  }

  let aiResult = data.aiResult;

  if (typeof data.anomalyDetected !== "undefined") {
    aiResult = data.anomalyDetected ? "ANOMALY" : "NORMAL";
  }

  if (aiResult && typeof data.forecastRisk === "undefined") {
    setStateBadge(el(ids.aiResult), aiResult);
  }

  if (typeof data.anomalyScore !== "undefined") {
    const score = Number(data.anomalyScore);
    safeSetText(
      ids.anomalyScore,
      Number.isFinite(score) ? score.toFixed(2) : data.anomalyScore
    );
  }

  updateForecast(data);

  const actuator = data.actuatorState ?? data.trafficLight;

  if (actuator) {
    setTrafficLightState(actuator);
    safeSetText(ids.connectionState, "Active");
  }

  updateDiagnostics(data);

  const nowText = new Date().toLocaleTimeString();

  safeSetText(ids.lastTelemetry, nowText);
  safeSetText(ids.lastTelemetryDiag, nowText);

  // Nếu ESP gửi được telemetry qua websocket thì webserver đang reachable.
  if (typeof data.wifiConnected === "undefined") {
    const isApMode = window.location.hostname === "192.168.4.1";
    const text = isApMode ? "AP Mode" : "Connected";

    safeSetText(ids.statusWifi, text);
    safeSetText(ids.connectionState, isApMode ? "AP Mode" : "Active");

    if (el(ids.wifiStatus)) {
      el(ids.wifiStatus).textContent = isApMode ? "WiFi AP Mode" : "WiFi Connected";
      el(ids.wifiStatus).classList.remove("disconnected");
      el(ids.wifiStatus).classList.add("connected");
    }
  }

  safeSetText(ids.jsonPreview, JSON.stringify(data, null, 2));

  addLog("Telemetry received");

  if (Number.isFinite(temperature) || Number.isFinite(humidity)) {
    pushChartData(
      Number.isFinite(temperature) ? temperature : null,
      Number.isFinite(humidity) ? humidity : null
    );
  }
}

function connectWebSocket() {
  if (
    ws &&
    (ws.readyState === WebSocket.OPEN || ws.readyState === WebSocket.CONNECTING)
  ) {
    return;
  }

  const url = `ws://${window.location.hostname}/ws`;
  ws = new WebSocket(url);

  ws.onopen = () => {
    setPill(el(ids.wsStatus), "WS Connected", "WS Disconnected", true);

    const isApMode = window.location.hostname === "192.168.4.1";

    safeSetText(ids.connectionState, isApMode ? "AP Mode" : "Active");
    safeSetText(ids.statusWifi, isApMode ? "AP Mode" : "Connected");

    if (el(ids.wifiStatus)) {
      el(ids.wifiStatus).textContent = isApMode ? "WiFi AP Mode" : "WiFi Connected";
      el(ids.wifiStatus).classList.remove("disconnected");
      el(ids.wifiStatus).classList.add("connected");
    }

    addLog("WebSocket connected");
    showToast("WebSocket connected", "success");
  };

  ws.onclose = () => {
    setPill(el(ids.wsStatus), "WS Connected", "WS Disconnected", false);

    addLog("WebSocket disconnected, reconnecting...");

    clearTimeout(reconnectTimer);
    reconnectTimer = setTimeout(connectWebSocket, 2000);
  };

  ws.onerror = () => {
    addLog("WebSocket error");
  };

  ws.onmessage = (event) => {
    try {
      const data = JSON.parse(event.data);
      updateTelemetry(data);
    } catch (err) {
      addLog(`JSON parse error: ${err.message}`);
    }
  };
}

function sendJson(payload) {
  const text = JSON.stringify(payload);

  if (!ws || ws.readyState !== WebSocket.OPEN) {
    addLog(`Cannot send, WS disconnected: ${text}`);
    showToast("WebSocket disconnected", "error");
    return false;
  }

  ws.send(text);
  return true;
}

function sendControlCommand(command, activity) {
  if (sendJson(command)) {
    addHistory(activity);
    addLog(activity);
    showToast(activity, "success");
  }
}

function handleTrafficClick(event) {
  const state = event.target.dataset.traffic;

  if (!state) return;

  setTrafficLightState(state);

  if (ws && ws.readyState === WebSocket.OPEN) {
    sendControlCommand(
      { page: "control", device: "traffic_light", state },
      `Traffic light => ${state}`
    );
  } else {
    addLog("Traffic light command not sent: WS disconnected");
    addHistory(`Traffic light => ${state} (not sent)`);
  }
}

function handleGpioSubmit(event) {
  event.preventDefault();

  const pinInput = el("gpioPin");
  const modeInput = el("gpioMode");
  const stateInput = el("gpioState");
  const valueInput = el("gpioValue");

  if (!pinInput || !modeInput || !stateInput || !valueInput) return;

  const pin = Number(pinInput.value);
  const mode = modeInput.value;
  const state = stateInput.value;
  const value = Number(valueInput.value);

  let payload;
  let activity;

  if (mode === "PWM") {
    payload = { page: "control", device: "gpio", pin, mode, value };
    activity = `GPIO${pin} PWM => ${value}`;
  } else {
    payload = { page: "control", device: "gpio", pin, mode, state };
    activity = `GPIO${pin} ${mode} => ${state}`;
  }

  sendControlCommand(payload, activity);
}

function handleConfigSave(event) {
  event.preventDefault();

  const ssidInput = el("ssid");
  const passwordInput = el("wifiPassword");
  const serverInput = el("server");
  const portInput = el("port");
  const tokenInput = el("token");

  const apNameInput = el("apName");
  const apPasswordInput = el("apPassword");
  const sensorIntervalInput = el("sensorInterval");
  const publishIntervalInput = el("publishInterval");

  if (!ssidInput || !passwordInput || !serverInput || !portInput || !tokenInput) {
    showToast("Missing configuration fields", "error");
    return;
  }

  const payload = {
    page: "setting",
    value: {
      ssid: ssidInput.value.trim(),
      password: passwordInput.value,
      server: serverInput.value.trim(),
      port: portInput.value.trim(),
      token: tokenInput.value.trim(),
      apName: apNameInput ? apNameInput.value.trim() : "",
      apPassword: apPasswordInput ? apPasswordInput.value : "",
      sensorInterval: sensorIntervalInput ? sensorIntervalInput.value.trim() : "",
      publishInterval: publishIntervalInput ? publishIntervalInput.value.trim() : "",
    },
  };

  if (sendJson(payload)) {
    addHistory("Saved configuration");
    addLog("Configuration sent");
    showToast("Configuration sent. ESP32 may restart.", "success");
  }
}

function handleConnectClick() {
  const ssidInput = el("ssid");
  const passwordInput = el("wifiPassword");
  const serverInput = el("server");
  const portInput = el("port");
  const tokenInput = el("token");

  const apNameInput = el("apName");
  const apPasswordInput = el("apPassword");

  if (!ssidInput || !passwordInput || !serverInput || !portInput || !tokenInput) {
    showToast("Missing connection fields", "error");
    return;
  }

  const payload = {
    page: "setting",
    value: {
      ssid: ssidInput.value.trim(),
      password: passwordInput.value,
      server: serverInput.value.trim(),
      port: portInput.value.trim(),
      token: tokenInput.value.trim(),
      apName: apNameInput ? apNameInput.value.trim() : "",
      apPassword: apPasswordInput ? apPasswordInput.value : "",
      action: "connect",
    },
  };

  if (sendJson(payload)) {
    addHistory("Connect command sent");
    addLog("Connect button pressed");
    showToast("Connect command sent", "success");
  }
}

function handleScanWifi() {
  addHistory("WiFi scan requested");
  addLog("Scan WiFi requested");
  showToast("WiFi scan requested", "info");
}

function setModeDisplay() {
  const displayEl = el("currentModeDisplay");
  const autoBtn = el("autoModeBtn");
  const manualBtn = el("manualModeBtn");

  const ledCard = el("ledControlCard");
  const neoCard = el("neoControlCard");

  if (displayEl) {
    displayEl.textContent = isManualMode
      ? "MANUAL MODE ACTIVE"
      : "AUTO MODE ACTIVE";
  }

  if (autoBtn) autoBtn.classList.toggle("active", !isManualMode);
  if (manualBtn) manualBtn.classList.toggle("active", isManualMode);

  if (ledCard) ledCard.style.display = isManualMode ? "block" : "none";
  if (neoCard) neoCard.style.display = isManualMode ? "block" : "none";
}

function handleModeSwitch(toManual) {
  isManualMode = toManual;
  setModeDisplay();

  const state = toManual ? "MANUAL" : "AUTO";

  sendControlCommand(
    { page: "control", device: "mode", state },
    `Switched to ${state} MODE`
  );
}

function handleApplyLedSettings() {
  const stateInput = el("manualLedState");
  const blinkInput = el("manualLedBlink");

  if (!stateInput || !blinkInput) return;

  const state = stateInput.value;
  const blinkMs = Number(blinkInput.value);

  const payload = {
    page: "control",
    device: "led",
    state,
    blinkMs,
  };

  const activity = `LED ${state} blink ${blinkMs}ms`;

  if (ws && ws.readyState === WebSocket.OPEN) {
    sendControlCommand(payload, activity);
  } else {
    addLog("LED command not sent: WS disconnected");
    addHistory(`${activity} (not sent)`);
    showToast("LED command not sent", "error");
  }
}

function handleApplyNeoSettings() {
  const colorInput = el("manualNeoColor");
  const brightnessInput = el("manualNeoBrightness");
  const blinkInput = el("manualNeoBlink");

  if (!colorInput || !brightnessInput || !blinkInput) return;

  const color = colorInput.value;
  const brightness = Number(brightnessInput.value);
  const blinkMs = Number(blinkInput.value);

  const payload = {
    page: "control",
    device: "neopixel",
    color,
    brightness,
    blinkMs,
  };

  const activity = `NeoPixel ${color} brightness ${brightness} blink ${blinkMs}ms`;

  if (ws && ws.readyState === WebSocket.OPEN) {
    sendControlCommand(payload, activity);
  } else {
    addLog("NeoPixel command not sent: WS disconnected");
    addHistory(`${activity} (not sent)`);
    showToast("NeoPixel command not sent", "error");
  }
}

function handleNeoSend() {
  const colorInput = el("neoColor");
  const brightnessInput = el("neoBrightness");

  if (!colorInput || !brightnessInput) return;

  const color = colorInput.value;
  const brightness = Number(brightnessInput.value);

  sendControlCommand(
    { page: "control", device: "neopixel", color, brightness },
    `NeoPixel => ${color} @ ${brightness}`
  );
}

function setPage(targetId) {
  document.querySelectorAll(".page").forEach((section) => {
    section.classList.toggle("active", section.id === targetId);
  });

  document.querySelectorAll(".nav-link").forEach((button) => {
    button.classList.toggle("active", button.dataset.target === targetId);
  });
}

function initNavigation() {
  document.querySelectorAll(".nav-link").forEach((button) => {
    button.addEventListener("click", () => setPage(button.dataset.target));
  });
}

function updateClock() {
  safeSetText(ids.timeStatus, new Date().toLocaleTimeString());
}

function initControls() {
  initNavigation();

  const autoModeBtn = el("autoModeBtn");
  const manualModeBtn = el("manualModeBtn");
  const applyLedBtn = el("applyLedBtn");
  const applyNeoBtn = el("applyNeoBtn");

  if (autoModeBtn) {
    autoModeBtn.addEventListener("click", () => handleModeSwitch(false));
  }

  if (manualModeBtn) {
    manualModeBtn.addEventListener("click", () => handleModeSwitch(true));
  }

  if (applyLedBtn) {
    applyLedBtn.addEventListener("click", handleApplyLedSettings);
  }

  if (applyNeoBtn) {
    applyNeoBtn.addEventListener("click", handleApplyNeoSettings);
  }

  const brightnessInput = el("manualNeoBrightness");
  const brightnessValue = el("brightnessValue");

  if (brightnessInput && brightnessValue) {
    brightnessInput.addEventListener("input", (event) => {
      brightnessValue.textContent = event.target.value;
    });
  }

  const neoSend = el("neoSend");
  const gpioForm = el("gpioForm");
  const configForm = el("configForm");
  const connectBtn = el("connectBtn");
  const scanWifi = el("scanWifi");

  if (neoSend) neoSend.addEventListener("click", handleNeoSend);
  if (gpioForm) gpioForm.addEventListener("submit", handleGpioSubmit);
  if (configForm) configForm.addEventListener("submit", handleConfigSave);
  if (connectBtn) connectBtn.addEventListener("click", handleConnectClick);
  if (scanWifi) scanWifi.addEventListener("click", handleScanWifi);

  document.querySelectorAll("[data-traffic]").forEach((button) => {
    button.addEventListener("click", handleTrafficClick);
  });

  setModeDisplay();
}

window.addEventListener("DOMContentLoaded", () => {
  initCharts();
  initControls();
  connectWebSocket();
  updateClock();

  setInterval(updateClock, 1000);

  setTrafficLightState("AUTO");
  setStateBadge(el(ids.systemState), "NORMAL");
  setStateBadge(el(ids.aiResult), "WARMUP");
  setStateBadge(el(ids.forecastRisk), "WARMUP");

  safeSetAny(["predictedTemp1h", "forecastTemp", "predTemp1h"], "--");
  safeSetAny(["predictedHumi1h", "forecastHumi", "predHumi1h"], "--");
  safeSetAny(
    ["recommendation", "forecastRecommendation", "aiRecommendation"],
    "Waiting for forecast data"
  );
  safeSetAny(["autoAction", "forecastAction", "recommendedAction"], "NONE");

  addLog("Dashboard loaded");
});