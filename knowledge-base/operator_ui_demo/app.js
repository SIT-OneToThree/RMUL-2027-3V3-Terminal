const params = new URLSearchParams(window.location.search);
const state = params.get("state") || "normal";

document.body.dataset.state = state;

const phase = document.querySelector("#phase");
const clock = document.querySelector("#matchClock");
const videoLatency = document.querySelector("#videoLatency");
const bitrate = document.querySelector("#bitrate");
const frameAge = document.querySelector("#frameAge");
const packetLoss = document.querySelector("#packetLoss");
const videoAlertTitle = document.querySelector("#videoAlertTitle");
const videoAlertDetail = document.querySelector("#videoAlertDetail");
const videoStatus = document.querySelector("#videoStatus strong");
const mqttStatus = document.querySelector("#mqttStatus strong");
const safetyText = document.querySelector("#safetyText");
const safetyReason = document.querySelector("#safetyReason");
const systemState = document.querySelector("#systemState");
const hpValue = document.querySelector("#hpValue");
const hpFill = document.querySelector("#hpFill");
const heatValue = document.querySelector("#heatValue");
const heatFill = document.querySelector("#heatFill");
const ammoValue = document.querySelector("#ammoValue");
const ammoNote = document.querySelector("#ammoNote");

let remainingSeconds = 239;

function renderClock() {
  const minutes = String(Math.floor(remainingSeconds / 60)).padStart(2, "0");
  const seconds = String(remainingSeconds % 60).padStart(2, "0");
  clock.textContent = `${minutes}:${seconds}`;
}

function setMetric(element, value) {
  element.textContent = value;
}

function applyDemoState() {
  if (state === "stale") {
    phase.textContent = "比赛中";
    systemState.textContent = "视频链路异常";
    systemState.style.color = "var(--red)";
    videoStatus.textContent = "STALE";
    mqttStatus.textContent = "11 ms";
    safetyText.textContent = "禁止动作";
    safetyReason.textContent = "视频断流 842 ms · 等待恢复";
    videoAlertTitle.textContent = "视频断流";
    videoAlertDetail.textContent = "最后有效帧 842 ms 前，键鼠输入已清零";
    videoLatency.textContent = "---";
    frameAge.textContent = "842 ms";
    packetLoss.textContent = "丢包 8.6%";
    bitrate.textContent = "0.0 Mbit/s";
    ammoValue.textContent = "168";
    ammoNote.textContent = "射击联锁：视频异常";
    ammoNote.style.color = "var(--red)";
    return;
  }

  if (state === "fault") {
    phase.textContent = "比赛中";
    systemState.textContent = "主链路故障";
    systemState.style.color = "var(--red)";
    videoStatus.textContent = "OFFLINE";
    mqttStatus.textContent = "断开";
    safetyText.textContent = "禁止动作";
    safetyReason.textContent = "MQTT 与视频均异常 · 故障码 NET-02";
    videoAlertTitle.textContent = "主链路中断";
    videoAlertDetail.textContent = "MQTT 与视频链路均不可用，输入源已禁用";
    videoLatency.textContent = "---";
    frameAge.textContent = "1.4 s";
    packetLoss.textContent = "丢包 100%";
    bitrate.textContent = "0.0 Mbit/s";
    hpValue.textContent = "287";
    hpFill.style.width = "95%";
    heatValue.textContent = "38";
    heatFill.style.width = "17%";
    ammoValue.textContent = "168";
    ammoNote.textContent = "射击联锁：链路异常";
    ammoNote.style.color = "var(--red)";
    return;
  }

  if (state === "warning") {
    systemState.textContent = "弹药余量偏低";
    systemState.style.color = "var(--amber)";
    safetyText.textContent = "允许操作";
    safetyReason.textContent = "链路正常 · 弹药低于 10%";
    ammoValue.textContent = "26";
    ammoNote.textContent = "低弹药提醒";
    ammoNote.style.color = "var(--amber)";
    heatValue.textContent = "191";
    heatFill.style.width = "83%";
    heatFill.style.background = "var(--amber)";
  }
}

function updateLiveNumbers() {
  if (state !== "normal") {
    return;
  }
  const jitter = Math.sin(Date.now() / 700);
  videoLatency.textContent = `${Math.round(20 + jitter * 2)} ms`;
  frameAge.textContent = `${Math.round(16 + jitter)} ms`;
  bitrate.textContent = `${(7.8 + jitter * 0.3).toFixed(1)} Mbit/s`;
  packetLoss.textContent = `丢包 ${(0.15 + Math.abs(jitter) * 0.08).toFixed(2)}%`;
}

applyDemoState();
renderClock();

setInterval(() => {
  if (remainingSeconds > 0) {
    remainingSeconds -= 1;
    renderClock();
  }
}, 1000);

setInterval(updateLiveNumbers, 700);
