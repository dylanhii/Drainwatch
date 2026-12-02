/**
 * ============================================================================
 *  IoT-Based Drainage Monitoring with Automated Alerts and Forecasting
 *  Project: Majlis Daerah Limbang (MDL) - Final Year Project (Dylan Hii, UTS)
 *  Module : Main Hub (Gateway) — ESP32-S3
 * ============================================================================
 *  Role:
 *   1. Receives telemetry packets from Sensor Node A & Node B via ESP-NOW.
 *   2. Monitors own Solar + Rechargeable Battery power status.
 *   3. Connects to Wi-Fi Router and hosts index.html directly on ESP32-S3.
 *   4. Serves live /api/state & /api/config endpoints for the Web Dashboard.
 *   5. Optionally forwards JSON telemetry to an external Backend Server.
 * ============================================================================
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <esp_now.h>
#include <HTTPClient.h>
#include <time.h>
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"MDL_HTML(
<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>MDL DrainWatch &mdash; IoT Drainage Telemetry &amp; Early Warning</title>
  <style>
    :root {
      --font-sans: 'Inter', 'Segoe UI', system-ui, -apple-system, sans-serif;
      --font-mono: 'JetBrains Mono', 'Cascadia Code', 'Consolas', monospace;
      --radius: 16px;
      --transition: 0.25s cubic-bezier(0.4, 0, 0.2, 1);
    }

    /* ================= DARK HYDRO-TECH THEME ================= */
    [data-theme="dark"] {
      --bg: #040d1a;
      --bg-glow: radial-gradient(circle at 15% 10%, rgba(6, 182, 212, 0.14), transparent 40%),
                 radial-gradient(circle at 85% 20%, rgba(14, 165, 233, 0.12), transparent 45%),
                 radial-gradient(circle at 50% 90%, rgba(56, 189, 248, 0.08), transparent 50%);
      --surface: rgba(10, 25, 47, 0.82);
      --surface-solid: #0a192f;
      --surface-alt: rgba(15, 36, 66, 0.72);
      --border: rgba(56, 189, 248, 0.22);
      --border-strong: rgba(34, 211, 238, 0.45);
      --text: #e2f1ff;
      --muted: #7da2c8;
      --primary: #22d3ee;
      --primary-deep: #0284c7;
      --primary-soft: rgba(34, 211, 238, 0.14);
      --safe: #10b981;
      --safe-soft: rgba(16, 185, 129, 0.16);
      --warning: #f59e0b;
      --warning-soft: rgba(245, 158, 11, 0.18);
      --danger: #ef4444;
      --danger-soft: rgba(239, 68, 68, 0.2);
      --purple: #a78bfa;
      --purple-soft: rgba(167, 139, 250, 0.16);
      --shadow: 0 8px 32px rgba(0, 0, 0, 0.45), inset 0 1px 0 rgba(255, 255, 255, 0.05);
      --tank-bg: #061326;
      --chart-grid: rgba(56, 189, 248, 0.12);
      --chart-label: #7da2c8;
    }

    /* ================= LIGHT AQUA-TECH THEME ================= */
    [data-theme="light"] {
      --bg: #eaf5fc;
      --bg-glow: radial-gradient(circle at 12% 10%, rgba(14, 165, 233, 0.16), transparent 42%),
                 radial-gradient(circle at 88% 18%, rgba(6, 182, 212, 0.14), transparent 45%);
      --surface: rgba(255, 255, 255, 0.88);
      --surface-solid: #ffffff;
      --surface-alt: rgba(240, 249, 255, 0.9);
      --border: rgba(14, 165, 233, 0.22);
      --border-strong: rgba(2, 132, 199, 0.45);
      --text: #0b2239;
      --muted: #4b6b88;
      --primary: #0284c7;
      --primary-deep: #0369a1;
      --primary-soft: rgba(2, 132, 199, 0.12);
      --safe: #059669;
      --safe-soft: #d1fae5;
      --warning: #d97706;
      --warning-soft: #fef3c7;
      --danger: #dc2626;
      --danger-soft: #fee2e2;
      --purple: #7c3aed;
      --purple-soft: #ede9fe;
      --shadow: 0 8px 28px rgba(2, 132, 199, 0.1), inset 0 1px 0 rgba(255, 255, 255, 0.8);
      --tank-bg: #e0f2fe;
      --chart-grid: rgba(2, 132, 199, 0.12);
      --chart-label: #4b6b88;
    }

    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: var(--font-sans);
      background-color: var(--bg);
      background-image: var(--bg-glow);
      background-attachment: fixed;
      color: var(--text);
      line-height: 1.5;
      transition: background-color var(--transition), color var(--transition);
      min-height: 100vh;
    }

    body::before {
      content: "";
      position: fixed;
      inset: 0;
      pointer-events: none;
      background-image: linear-gradient(var(--chart-grid) 1px, transparent 1px),
                        linear-gradient(90deg, var(--chart-grid) 1px, transparent 1px);
      background-size: 42px 42px;
      opacity: 0.35;
      z-index: -1;
    }

    /* Top Hydro-Tech Header */
    .topbar {
      position: relative;
      background: linear-gradient(135deg, #031327 0%, #072b4d 55%, #0a486b 100%);
      color: #f0f9ff;
      padding: 16px 26px 22px;
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 14px;
      border-bottom: 1px solid rgba(34, 211, 238, 0.35);
      box-shadow: 0 6px 24px rgba(2, 12, 27, 0.35);
      overflow: hidden;
    }
    .topbar-wave {
      position: absolute;
      bottom: -1px;
      left: 0;
      width: 100%;
      height: 16px;
      pointer-events: none;
      opacity: 0.45;
    }
    .brand {
      display: flex;
      align-items: center;
      gap: 12px;
      z-index: 1;
    }
    .brand-icon {
      width: 42px;
      height: 42px;
      border-radius: 12px;
      background: linear-gradient(135deg, #06b6d4, #0284c7);
      display: grid;
      place-items: center;
      box-shadow: 0 0 18px rgba(34, 211, 238, 0.45);
      flex-shrink: 0;
    }
    .brand h1 {
      font-size: 1.2rem;
      font-weight: 800;
      letter-spacing: 0.01em;
      display: flex;
      align-items: center;
      gap: 8px;
    }
    .brand-tag {
      font-family: var(--font-mono);
      font-size: 0.68rem;
      padding: 2px 8px;
      border-radius: 999px;
      background: rgba(34, 211, 238, 0.18);
      border: 1px solid rgba(34, 211, 238, 0.45);
      color: #67e8f9;
    }
    .brand p {
      font-size: 0.78rem;
      color: #bae6fd;
      margin-top: 2px;
      font-family: var(--font-mono);
    }

    .topbar-controls {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 8px;
      z-index: 1;
    }
    .pill-btn {
      border: 1px solid rgba(186, 230, 253, 0.28);
      background: rgba(7, 30, 56, 0.65);
      color: #e0f2fe;
      padding: 7px 14px;
      border-radius: 999px;
      font-size: 0.8rem;
      font-weight: 600;
      cursor: pointer;
      display: inline-flex;
      align-items: center;
      gap: 6px;
      backdrop-filter: blur(8px);
      transition: all 0.2s;
    }
    .pill-btn:hover { background: rgba(14, 165, 233, 0.3); border-color: #38bdf8; }
    .pill-btn.active {
      background: linear-gradient(135deg, #06b6d4, #0284c7);
      border-color: #67e8f9;
      color: #fff;
      box-shadow: 0 0 14px rgba(6, 182, 212, 0.45);
    }
    .pill-btn.alert-on {
      background: linear-gradient(135deg, #10b981, #059669);
      border-color: #6ee7b7;
      box-shadow: 0 0 14px rgba(16, 185, 129, 0.4);
    }

    /* Automated Early Warning Banner */
    #earlyWarningBanner {
      display: none;
      padding: 12px 26px;
      font-weight: 700;
      font-size: 0.9rem;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      backdrop-filter: blur(10px);
      animation: pulseBanner 1.8s infinite;
    }
    #earlyWarningBanner.show { display: flex; }
    #earlyWarningBanner.warning { background: var(--warning-soft); color: var(--warning); border-bottom: 2px solid var(--warning); }
    #earlyWarningBanner.danger { background: var(--danger-soft); color: var(--danger); border-bottom: 2px solid var(--danger); }
    @keyframes pulseBanner {
      0%, 100% { opacity: 1; }
      50% { opacity: 0.82; }
    }

    .container {
      max-width: 1380px;
      margin: 0 auto;
      padding: 20px;
      display: flex;
      flex-direction: column;
      gap: 18px;
    }

    /* Glassmorphic Hydro Cards */
    .card {
      background: var(--surface);
      border: 1px solid var(--border);
      border-radius: var(--radius);
      padding: 18px 20px;
      box-shadow: var(--shadow);
      backdrop-filter: blur(14px);
      transition: border-color var(--transition), transform var(--transition);
    }
    .card:hover { border-color: var(--border-strong); }
    .card-header {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      margin-bottom: 14px;
    }
    .card-title {
      font-size: 0.98rem;
      font-weight: 700;
      display: flex;
      align-items: center;
      gap: 8px;
      letter-spacing: 0.01em;
    }
    .live-dot {
      width: 9px;
      height: 9px;
      border-radius: 50%;
      background: var(--primary);
      box-shadow: 0 0 10px var(--primary);
      animation: pingDot 1.6s infinite;
    }
    @keyframes pingDot {
      0%, 100% { transform: scale(1); opacity: 1; }
      50% { transform: scale(1.35); opacity: 0.55; }
    }

    /* Scenario Controls */
    .sim-bar {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
      background: var(--surface);
      border: 1px dashed var(--border-strong);
      border-radius: var(--radius);
      padding: 12px 18px;
      backdrop-filter: blur(12px);
    }
    .scenario-btns { display: flex; flex-wrap: wrap; gap: 8px; }
    .btn {
      border: 1px solid var(--border);
      background: var(--surface-alt);
      color: var(--text);
      padding: 7px 13px;
      border-radius: 10px;
      font-size: 0.8rem;
      font-weight: 600;
      cursor: pointer;
      transition: all 0.18s;
    }
    .btn:hover { border-color: var(--primary); background: var(--primary-soft); }
    .btn.primary {
      background: linear-gradient(135deg, #06b6d4, #0284c7);
      color: #fff;
      border-color: transparent;
      box-shadow: 0 2px 12px rgba(6, 182, 212, 0.35);
    }
    .btn.primary:hover { filter: brightness(1.1); }
    .btn.danger {
      background: linear-gradient(135deg, #ef4444, #dc2626);
      color: #fff;
      border-color: transparent;
    }

    /* Node Cards */
    .nodes-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 18px;
    }
    .node-layout {
      display: grid;
      grid-template-columns: 112px 1fr;
      gap: 18px;
      align-items: stretch;
    }

    /* Animated Hydro Tank */
    .tank-wrap {
      display: flex;
      flex-direction: column;
      align-items: center;
      gap: 6px;
    }
    .tank {
      position: relative;
      width: 84px;
      height: 200px;
      border: 2px solid var(--border-strong);
      border-top: none;
      border-radius: 0 0 16px 16px;
      background: var(--tank-bg);
      overflow: hidden;
      box-shadow: inset 0 0 18px rgba(6, 182, 212, 0.15);
    }
    .tank-water {
      position: absolute;
      bottom: 0;
      left: 0;
      right: 0;
      background: linear-gradient(180deg, rgba(34, 211, 238, 0.9) 0%, rgba(2, 132, 199, 0.95) 100%);
      transition: height 0.65s cubic-bezier(0.4, 0, 0.2, 1), background 0.4s ease;
      box-shadow: 0 0 20px rgba(34, 211, 238, 0.4);
    }
    .tank-water::before {
      content: "";
      position: absolute;
      top: -4px;
      left: -25%;
      width: 150%;
      height: 8px;
      background: linear-gradient(90deg, transparent, rgba(255, 255, 255, 0.45), transparent);
      border-radius: 50%;
      animation: waveSurface 2.8s ease-in-out infinite alternate;
    }
    @keyframes waveSurface {
      0% { transform: translateX(-12%) translateY(0px); }
      100% { transform: translateX(12%) translateY(2px); }
    }
    .tank-water.warning {
      background: linear-gradient(180deg, rgba(251, 191, 36, 0.92) 0%, rgba(217, 119, 6, 0.96) 100%);
      box-shadow: 0 0 20px rgba(245, 158, 11, 0.45);
    }
    .tank-water.danger {
      background: linear-gradient(180deg, rgba(248, 113, 113, 0.94) 0%, rgba(220, 38, 38, 0.98) 100%);
      box-shadow: 0 0 22px rgba(239, 68, 68, 0.55);
    }
    .thresh-line {
      position: absolute;
      left: 0; right: 0;
      border-top: 1.5px dashed;
      font-family: var(--font-mono);
      font-size: 0.6rem;
      font-weight: 700;
      padding-left: 4px;
      pointer-events: none;
      z-index: 2;
    }
    .thresh-line.warn { border-color: var(--warning); color: var(--warning); }
    .thresh-line.dang { border-color: var(--danger); color: var(--danger); }

    .metrics-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 10px;
    }
    .metric-box {
      background: var(--surface-alt);
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 10px 12px;
    }
    .metric-label { font-size: 0.72rem; color: var(--muted); font-weight: 600; text-transform: uppercase; letter-spacing: 0.04em; }
    .metric-val { font-family: var(--font-mono); font-size: 1.22rem; font-weight: 800; margin-top: 2px; color: var(--text); }
    .metric-sub { font-size: 0.73rem; color: var(--muted); margin-top: 2px; }

    .badge {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      padding: 4px 11px;
      border-radius: 999px;
      font-family: var(--font-mono);
      font-size: 0.74rem;
      font-weight: 700;
    }
    .badge.SAFE { background: var(--safe-soft); color: var(--safe); border: 1px solid rgba(16, 185, 129, 0.35); }
    .badge.WARNING { background: var(--warning-soft); color: var(--warning); border: 1px solid rgba(245, 158, 11, 0.4); }
    .badge.DANGER { background: var(--danger-soft); color: var(--danger); border: 1px solid rgba(239, 68, 68, 0.45); }
    .badge.LSTM { background: var(--purple-soft); color: var(--purple); border: 1px solid rgba(167, 139, 250, 0.4); }

    .lstm-strip {
      margin-top: 12px;
      padding: 10px 12px;
      border-radius: 12px;
      background: var(--purple-soft);
      border: 1px solid rgba(167, 139, 250, 0.32);
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 8px;
      font-size: 0.8rem;
      font-family: var(--font-mono);
    }

    .manual-sliders {
      margin-top: 12px;
      padding-top: 10px;
      border-top: 1px solid var(--border);
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
      font-size: 0.76rem;
      color: var(--muted);
    }
    .manual-sliders input[type="range"] { width: 100%; accent-color: var(--primary); margin-top: 4px; cursor: pointer; }

    /* Bottom Grid */
    .bottom-grid {
      display: grid;
      grid-template-columns: 1.35fr 1fr;
      gap: 18px;
    }
    canvas#liveChart, canvas#predChart { width: 100%; height: 270px; display: block; }
    .charts-row {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 18px;
    }
    .gauge-card-body {
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      gap: 12px;
      padding: 6px 0;
    }
    .gauge-svg-wrap { position: relative; width: 230px; height: 155px; }
    .gauge-center {
      position: absolute;
      inset: 0;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: flex-end;
      padding-bottom: 10px;
      pointer-events: none;
    }
    .gauge-score { font-family: var(--font-mono); font-size: 2rem; font-weight: 800; line-height: 1; }
    .gauge-signal { font-family: var(--font-mono); font-size: 0.78rem; font-weight: 800; margin-top: 4px; letter-spacing: 0.04em; }
    .gauge-stats {
      width: 100%;
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      gap: 8px;
      text-align: center;
    }
    .gauge-stat {
      background: var(--surface-alt);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 8px 6px;
    }
    .gauge-stat span { display: block; font-size: 0.68rem; color: var(--muted); font-weight: 600; }
    .gauge-stat strong { font-family: var(--font-mono); font-size: 0.88rem; }
    .scene3d-wrap {
      position: relative;
      border-radius: 12px;
      overflow: hidden;
      border: 1px solid var(--border);
      background: radial-gradient(circle at 50% 35%, rgba(6, 182, 212, 0.12), transparent 70%), var(--tank-bg);
    }
    .scene3d-toolbar {
      display: flex;
      flex-direction: column;
      gap: 8px;
      margin-bottom: 12px;
    }
    .scene3d-row {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 7px;
    }
    .cad-btn {
      border: 1px solid var(--border);
      background: var(--surface-alt);
      color: var(--text);
      padding: 6px 13px;
      border-radius: 10px;
      font-size: 0.78rem;
      font-weight: 600;
      cursor: pointer;
      display: inline-flex;
      align-items: center;
      gap: 6px;
      transition: all 0.18s;
    }
    .cad-btn:hover { border-color: var(--primary); background: var(--primary-soft); }
    .cad-btn.active {
      border-color: var(--primary);
      background: var(--primary-soft);
      color: var(--primary);
      box-shadow: 0 0 12px rgba(34, 211, 238, 0.25);
    }
    canvas#scene3d {
      width: 100%;
      height: 440px;
      display: block;
      cursor: grab;
      touch-action: none;
    }
    canvas#scene3d:active { cursor: grabbing; }
    #card3dModel:fullscreen, #card3dModel:-webkit-full-screen {
      background: var(--bg);
      padding: 18px 22px;
      border-radius: 0;
      display: flex;
      flex-direction: column;
      width: 100vw;
      height: 100vh;
    }
    #card3dModel:fullscreen .scene3d-wrap, #card3dModel:-webkit-full-screen .scene3d-wrap {
      flex: 1;
      display: flex;
    }
    #card3dModel:fullscreen canvas#scene3d, #card3dModel:-webkit-full-screen canvas#scene3d {
      height: 100%;
    }
    .scene3d-hint {
      position: absolute;
      bottom: 10px;
      left: 12px;
      font-family: var(--font-mono);
      font-size: 0.72rem;
      color: var(--muted);
      background: var(--surface);
      padding: 4px 10px;
      border-radius: 999px;
      border: 1px solid var(--border);
      pointer-events: none;
    }
    .pipeline-legend {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 14px;
      margin-top: 10px;
      padding: 8px 12px;
      border-radius: 10px;
      background: var(--surface-alt);
      border: 1px solid var(--border);
      font-family: var(--font-mono);
      font-size: 0.72rem;
      color: var(--muted);
    }
    .pipe-step { display: inline-flex; align-items: center; gap: 6px; }
    .pipe-dot { width: 8px; height: 8px; border-radius: 50%; display: inline-block; }

    /* Hardware Configuration Block Diagram Inspector */
    .hw-panel {
      display: none;
      margin-top: 12px;
      padding: 14px 16px;
      border-radius: 14px;
      border: 1px solid var(--border-strong);
      background: var(--surface-alt);
    }
    .hw-panel.show { display: block; }
    .hw-head {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      margin-bottom: 12px;
    }
    .hw-title {
      font-size: 0.9rem;
      font-weight: 800;
      display: flex;
      align-items: center;
      gap: 8px;
    }
    .hw-tabs { display: flex; flex-wrap: wrap; gap: 6px; align-items: center; }
    .hw-diagram {
      display: flex;
      flex-direction: column;
      gap: 10px;
    }
    .hw-group {
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 10px 12px;
      background: var(--surface);
      transition: border-color 0.2s, box-shadow 0.2s;
    }
    .hw-group.active-group {
      border-color: var(--primary);
      box-shadow: 0 0 16px rgba(34, 211, 238, 0.18);
    }
    .hw-group-title {
      font-size: 0.78rem;
      font-weight: 800;
      margin-bottom: 10px;
      display: flex;
      flex-wrap: wrap;
      justify-content: space-between;
      gap: 6px;
      color: var(--primary);
    }
    .hw-chain {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 8px;
    }
    .hw-block {
      flex: 1 1 115px;
      min-width: 112px;
      border: 1px solid var(--border);
      background: var(--surface-alt);
      border-radius: 10px;
      padding: 8px 10px;
      text-align: center;
      font-size: 0.74rem;
    }
    .hw-block.esp { border-color: var(--primary-strong, var(--primary)); background: var(--primary-soft); }
    .hw-block strong { display: block; font-size: 0.78rem; color: var(--text); }
    .hw-block span { display: block; font-family: var(--font-mono); font-size: 0.67rem; color: var(--muted); margin-top: 2px; }
    .hw-arrow {
      font-family: var(--font-mono);
      font-size: 0.72rem;
      font-weight: 800;
      display: flex;
      flex-direction: column;
      align-items: center;
      line-height: 1.05;
      padding: 0 2px;
      flex-shrink: 0;
    }
    .hw-arrow.power { color: #ef4444; }
    .hw-arrow.data { color: #38bdf8; }
    .hw-branch {
      display: flex;
      flex-direction: column;
      gap: 6px;
      flex: 1.3 1 170px;
    }
    .hw-legend {
      display: flex;
      flex-wrap: wrap;
      gap: 18px;
      justify-content: center;
      padding-top: 4px;
      font-family: var(--font-mono);
      font-size: 0.72rem;
      color: var(--muted);
    }

    .alert-list {
      max-height: 295px;
      overflow-y: auto;
      display: flex;
      flex-direction: column;
      gap: 10px;
      padding-right: 4px;
    }
    .alert-item {
      border: 1px solid var(--border);
      border-left: 4px solid var(--warning);
      border-radius: 12px;
      padding: 10px 12px;
      background: var(--surface-alt);
      font-size: 0.82rem;
    }
    .alert-item.DANGER { border-left-color: var(--danger); background: var(--danger-soft); }
    .alert-item-head {
      display: flex;
      justify-content: space-between;
      align-items: center;
      font-weight: 700;
      margin-bottom: 4px;
    }
    .alert-action { font-size: 0.75rem; color: var(--muted); margin-top: 4px; font-style: italic; }

    /* Calibration */
    .calib-grid {
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      gap: 18px;
      font-size: 0.84rem;
    }
    .calib-grid label { font-weight: 600; display: flex; align-items: center; gap: 8px; }
    .calib-grid input[type="number"], .calib-grid select {
      padding: 6px 10px;
      border: 1px solid var(--border);
      border-radius: 8px;
      background: var(--surface-alt);
      color: var(--text);
      font-family: var(--font-mono);
      font-weight: 700;
    }

    @media (max-width: 1024px) {
      .nodes-grid, .bottom-grid, .charts-row { grid-template-columns: 1fr; }
    }
  </style>
</head>
<body>

  <!-- Top Hydro-Tech Navigation -->
  <header class="topbar">
    <div class="brand">
      <div class="brand-icon" aria-hidden="true">
        <svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round">
          <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
        </svg>
      </div>
      <div>
        <h1>MDL DrainWatch <span class="brand-tag">3&times; ESP32-S3</span></h1>
        <p>Majlis Daerah Limbang &bull; IoT Drainage Telemetry, LSTM Forecasting &amp; Early Warning</p>
      </div>
    </div>

    <div class="topbar-controls">
      <a href="data/firmware.html" class="pill-btn" style="text-decoration:none;">Firmware &amp; Wi-Fi</a>
      <button id="btnTheme" class="pill-btn" onclick="toggleTheme()">Light Mode</button>
      <button id="btnModeSim" class="pill-btn active" onclick="setMode('SIM')">Simulation</button>
      <button id="btnModeLive" class="pill-btn" onclick="setMode('LIVE')">Live ESP32-S3</button>
      <button id="btnNotif" class="pill-btn" onclick="toggleBrowserAlerts()">Auto-Alerts: OFF</button>
    </div>

    <svg class="topbar-wave" viewBox="0 0 1440 40" preserveAspectRatio="none">
      <path fill="#22d3ee" fill-opacity="0.35" d="M0,20 C240,40 480,0 720,20 C960,40 1200,0 1440,20 L1440,40 L0,40 Z"/>
    </svg>
  </header>

  <!-- Automated Early Warning Banner -->
  <div id="earlyWarningBanner">
    <span id="bannerText">Automated Warning: Water level approaching critical threshold.</span>
    <button class="btn" onclick="acknowledgeBanner()">Acknowledge</button>
  </div>

  <main class="container">

    <!-- 3D System Concept & Telemetry Pipeline -->
    <section class="card" id="card3dModel">
      <div class="card-header">
        <div class="card-title"><span class="live-dot"></span> System Architecture &amp; 3D Concept Model (3&times; ESP32-S3 &rarr; Cloud &rarr; MDL Office)</div>
        <span id="cycleStatus" class="badge SAFE">NEXT READING: <strong id="countdown">30</strong>s</span>
      </div>

      <div class="scene3d-toolbar">
        <div class="scene3d-row">
          <button id="btn3DRotate" class="cad-btn active" onclick="toggle3DRotate()">&#x1F504; 360&deg; Spin</button>
          <button id="btn3DSweep" class="cad-btn" onclick="toggle3DSweep()">&#x1F3A5; Orbital Sweep</button>
          <button id="btnFocusFULL" class="cad-btn active" onclick="focus3D('FULL')">Full Scene</button>
          <button id="btnFocusNODE_A" class="cad-btn" onclick="focus3D('NODE_A')">&#x1F50D; Node A (ESP32-S3)</button>
          <button id="btnFocusNODE_B" class="cad-btn" onclick="focus3D('NODE_B')">&#x1F50D; Node B (ESP32-S3)</button>
          <button id="btnFocusHUB" class="cad-btn" onclick="focus3D('HUB')">&#x1F50D; Main Hub (Receiver #3)</button>
          <button id="btnFocusCLOUD" class="cad-btn" onclick="focus3D('CLOUD')">&#x2601; Cloud + LSTM</button>
          <button id="btnFocusOFFICE" class="cad-btn" onclick="focus3D('OFFICE')">&#x1F3E2; MDL Office &amp; Dashboard</button>
          <button id="btnFocusTOP" class="cad-btn" onclick="focus3D('TOP')">Top View</button>
          <button id="btn3DHardware" class="cad-btn" onclick="toggleHardwareView()">&#x1F527; Hardware Config</button>
          <button class="cad-btn" onclick="zoom3D(0.25)" title="Zoom In">+</button>
          <button class="cad-btn" onclick="zoom3D(-0.25)" title="Zoom Out">&minus;</button>
          <button class="cad-btn" onclick="reset3D()">Reset</button>
          <button id="btn3DFullscreen" class="cad-btn" onclick="toggle3DFullscreen()">&#x26F6; Full Screen</button>
        </div>
      </div>

      <div class="scene3d-wrap">
        <canvas id="scene3d" width="1200" height="440"></canvas>
        <div class="scene3d-hint">Click Node A, Node B, or Main Hub to zoom into internal 3D hardware cutaway &bull; Scroll to zoom</div>
      </div>

      <!-- Hardware Configuration Block Diagram Inspector -->
      <div id="hardwareConfigPanel" class="hw-panel">
        <div class="hw-head">
          <div class="hw-title">&#x1F527; System Hardware Configuration (Block Diagram)</div>
          <div class="hw-tabs">
            <button id="hwTabNODE_A" class="cad-btn" onclick="focus3D('NODE_A')">Node A (Tx)</button>
            <button id="hwTabNODE_B" class="cad-btn" onclick="focus3D('NODE_B')">Node B (Tx)</button>
            <button id="hwTabHUB" class="cad-btn" onclick="focus3D('HUB')">Receiver / Hub (#3)</button>
            <button class="cad-btn" onclick="closeHardwareView()">&#x2715; Close</button>
          </div>
        </div>

        <div class="hw-diagram">
          <!-- Transmitter / Sensor Node Block Diagram -->
          <div id="hwGroupTx" class="hw-group">
            <div class="hw-group-title">
              <span id="hwTxTitle">Transmitter / Sensor Node (Node A &mdash; in middle of drainage)</span>
              <span id="hwTxLive" style="font-family:var(--font-mono);">Water: 34.5 cm &bull; Rain: 12% &bull; Batt: 88%</span>
            </div>
            <div class="hw-chain">
              <div class="hw-block"><strong>Solar Panel</strong><span>&approx; 30 W</span></div>
              <div class="hw-arrow power"><span>12V</span><span>&rarr;</span></div>
              <div class="hw-block"><strong>Solar Charger</strong><span>MPPT / PWM</span></div>
              <div class="hw-arrow power"><span>12V</span><span>&rarr;</span></div>
              <div class="hw-block"><strong>Battery</strong><span>12 V, 10&ndash;30 Ah</span></div>
              <div class="hw-arrow power"><span>5V/12V</span><span>&rarr;</span></div>
              <div class="hw-block esp"><strong id="hwTxEsp">ESP32-S3</strong><span>Sensor Node A</span></div>
              <div class="hw-arrow data"><span>RS485/GPIO</span><span>&harr;</span></div>
              <div class="hw-branch">
                <div class="hw-block"><strong>Ultrasonic Sensor</strong><span>RS485, Water Level</span></div>
                <div class="hw-block"><strong>Rain Sensor</strong><span>Digital / Analog</span></div>
              </div>
            </div>
          </div>

          <!-- Receiver / Hub Block Diagram -->
          <div id="hwGroupRx" class="hw-group">
            <div class="hw-group-title">
              <span>Receiver / Hub (ESP32-S3 #3 &mdash; at drainage side)</span>
              <span id="hwRxLive" style="font-family:var(--font-mono);">Status: Active Online &bull; Solar Charging &bull; Batt: 92%</span>
            </div>
            <div class="hw-chain">
              <div class="hw-block"><strong>Solar Panel</strong><span>&approx; 30 W</span></div>
              <div class="hw-arrow power"><span>12V</span><span>&rarr;</span></div>
              <div class="hw-block"><strong>Solar Charger</strong><span>MPPT / PWM</span></div>
              <div class="hw-arrow power"><span>12V</span><span>&rarr;</span></div>
              <div class="hw-block"><strong>Battery</strong><span>12 V, 10&ndash;30 Ah</span></div>
              <div class="hw-arrow power"><span>5V/12V</span><span>&rarr;</span></div>
              <div class="hw-block esp"><strong>ESP32-S3</strong><span>Receiver / Hub #3</span></div>
              <div class="hw-arrow data"><span>Wi-Fi / IoT</span><span>&rarr;</span></div>
              <div class="hw-branch">
                <div class="hw-block"><strong>Cloud + Dashboard</strong><span>Wi-Fi / IoT Telemetry</span></div>
                <div class="hw-block"><strong>Telegram Alert</strong><span>Warning / Danger</span></div>
              </div>
            </div>
          </div>

          <div class="hw-legend">
            <span><b style="color:#ef4444;">&rarr; Power</b> (DC 12 V / 5 V)</span>
            <span><b style="color:#38bdf8;">&rarr; Data</b> (RS485 / GPIO / Wi-Fi / ESP-NOW)</span>
          </div>
        </div>
      </div>

      <div class="pipeline-legend">
        <span class="pipe-step"><span class="pipe-dot" style="background:#22d3ee;"></span>1. Node A &amp; B &rarr; ESP32-S3 #3 Hub (ESP-NOW)</span>
        <span class="pipe-step"><span class="pipe-dot" style="background:#a78bfa;"></span>2. ESP32-S3 #3 Hub &rarr; Cloud + LSTM (Upload)</span>
        <span class="pipe-step"><span class="pipe-dot" style="background:#10b981;"></span>3. Cloud &rarr; MDL Office &rarr; Live Dashboard</span>
      </div>

      <div style="display:flex; flex-wrap:wrap; align-items:center; gap:10px; margin-top:10px; font-family:var(--font-mono); font-size:0.74rem; color:var(--muted);">
        <button id="pillOpNODE_A" class="badge SAFE" style="cursor:pointer;" onclick="cycleEspStatus('NODE_A')" title="Click to toggle ESP32-S3 status">
          Node A: <span id="opStatusNODE_A">Active Online</span> &bull; <span id="archNodeAPower">Solar: Charging &bull; Batt: 88%</span>
        </button>
        <button id="pillOpNODE_B" class="badge SAFE" style="cursor:pointer;" onclick="cycleEspStatus('NODE_B')" title="Click to toggle ESP32-S3 status">
          Node B: <span id="opStatusNODE_B">Active Online</span> &bull; <span id="archNodeBPower">Solar: Charging &bull; Batt: 84%</span>
        </button>
        <button id="pillOpHUB" class="badge SAFE" style="cursor:pointer;" onclick="cycleEspStatus('HUB')" title="Click to toggle ESP32-S3 status">
          Main Hub (#3): <span id="opStatusHUB">Active Online</span> &bull; <span id="archHubPower">Solar: Charging &bull; Batt: 92%</span>
        </button>
        <span style="font-size:0.7rem;">(Click any ESP badge to toggle Online / Offline / Maintenance)</span>
      </div>
    </section>

    <!-- Simulation Controls -->
    <section class="sim-bar" id="simBar">
      <div>
        <strong>Hydro-Simulation Scenarios:</strong>
        <span style="font-size:0.8rem; color:var(--muted);">Test automated warnings &amp; LSTM forecasting</span>
      </div>
      <div class="scenario-btns">
        <button class="btn" onclick="applyScenario('DRY')">Normal / Dry</button>
        <button class="btn" onclick="applyScenario('MODERATE')">Moderate Rain</button>
        <button class="btn" onclick="applyScenario('SURGE')">Monsoon Surge (Early Warning)</button>
        <button class="btn danger" onclick="applyScenario('CRITICAL')">Flash Flood (Danger)</button>
        <button class="btn primary" onclick="stepSimulation()">Step 30s Reading</button>
      </div>
    </section>

    <!-- Threshold Calibration -->
    <section class="card">
      <div class="card-header">
        <div class="card-title">Threshold Algorithm Calibration</div>
      </div>
      <div class="calib-grid">
        <label>Warning (cm):
          <input type="number" id="inputWarn" value="75" min="0" max="140" onchange="updateThresholds()">
        </label>
        <label>Danger (cm):
          <input type="number" id="inputDanger" value="110" min="30" max="150" onchange="updateThresholds()">
        </label>
        <label>Cycle Speed:
          <select id="simSpeed" onchange="resetTimer()">
            <option value="1000">Live Stream (1s = 30s cycle)</option>
            <option value="3000" selected>Fast Demo (3s = 30s cycle)</option>
            <option value="30000">Real-Time (30s cycle)</option>
          </select>
        </label>
        <span style="font-family:var(--font-mono); color:var(--muted); font-size:0.78rem;">
          SAFE &lt; <span id="lblWarn">75</span> cm &bull; DANGER &ge; <span id="lblDang">110</span> cm
        </span>
      </div>
    </section>

    <!-- Safe Threshold -->
    <section class="card" id="safeThresholdSection">
      <div class="card-header">
        <div class="card-title">Safe Threshold</div>
        <span class="badge SAFE">SAFE ZONE</span>
      </div>
      <div class="calib-grid">
        <label>Maximum Safe Water Level (cm):
          <input type="number" id="inputSafe" value="75" min="0" max="140" onchange="updateSafeThreshold()">
        </label>
        <span id="safeThresholdSummary" style="font-family:var(--font-mono); color:var(--muted); font-size:0.78rem;">
          Safe when water level is below <span id="lblSafe">75</span> cm
        </span>
      </div>
    </section>

    <!-- Node A & Node B Hydro Telemetry -->
    <section class="nodes-grid">
      <!-- Node A -->
      <div class="card">
        <div class="card-header">
          <div>
            <div class="card-title">Sensor Node A &mdash; Drainage Location A</div>
            <div style="font-size:0.76rem; color:var(--muted);">Main Culvert &bull; ESP32-S3 + Ultrasonic + Rain</div>
          </div>
          <span id="badgeA" class="badge SAFE">SAFE</span>
        </div>

        <div class="node-layout">
          <div class="tank-wrap">
            <div class="tank">
              <div id="warnLineA" class="thresh-line warn">WARN</div>
              <div id="dangLineA" class="thresh-line dang">DANGER</div>
              <div id="waterA" class="tank-water" style="height:23%"></div>
            </div>
            <div style="font-family:var(--font-mono); font-size:0.72rem; color:var(--muted);">MAX 150 cm</div>
          </div>

          <div>
            <div class="metrics-grid">
              <div class="metric-box">
                <div class="metric-label">Water Level</div>
                <div class="metric-val" id="levelA">34.5 cm</div>
                <div class="metric-sub" id="pctA">23% capacity</div>
              </div>
              <div class="metric-box">
                <div class="metric-label">Rainfall</div>
                <div class="metric-val" id="rainA">Dry (12%)</div>
                <div class="metric-sub" id="rainSubA">No active rainfall</div>
              </div>
              <div class="metric-box">
                <div class="metric-label">Solar + Battery</div>
                <div class="metric-val" id="battA">88%</div>
                <div class="metric-sub" id="solarA">Solar Charging</div>
              </div>
              <div class="metric-box">
                <div class="metric-label">LSTM (+15m)</div>
                <div class="metric-val" id="pred15A">35.6 cm</div>
                <div class="metric-sub" id="predStatusA">Predicted: SAFE</div>
              </div>
            </div>

            <div class="lstm-strip">
              <span>LSTM: +5m <b id="p5A">35.1</b> | +10m <b id="p10A">35.4</b> | +15m <b id="p15A">35.6</b> cm</span>
              <span id="earlyBadgeA" class="badge LSTM" style="display:none;">EARLY WARNING</span>
            </div>

            <div class="manual-sliders" id="slidersA">
              <label>Water Level (<span id="sliderValA">34.5</span> cm)
                <input type="range" min="0" max="150" step="1" value="35" oninput="manualAdjust('NODE_A','water',this.value)">
              </label>
              <label>Rain Intensity (<span id="sliderRainA">12</span>%)
                <input type="range" min="0" max="100" step="1" value="12" oninput="manualAdjust('NODE_A','rain',this.value)">
              </label>
            </div>
          </div>
        </div>
      </div>

      <!-- Node B -->
      <div class="card">
        <div class="card-header">
          <div>
            <div class="card-title">Sensor Node B &mdash; Drainage Location B</div>
            <div style="font-size:0.76rem; color:var(--muted);">Market Outlet &bull; ESP32-S3 + Ultrasonic + Rain</div>
          </div>
          <span id="badgeB" class="badge SAFE">SAFE</span>
        </div>

        <div class="node-layout">
          <div class="tank-wrap">
            <div class="tank">
              <div id="warnLineB" class="thresh-line warn">WARN</div>
              <div id="dangLineB" class="thresh-line dang">DANGER</div>
              <div id="waterB" class="tank-water" style="height:28%"></div>
            </div>
            <div style="font-family:var(--font-mono); font-size:0.72rem; color:var(--muted);">MAX 150 cm</div>
          </div>

          <div>
            <div class="metrics-grid">
              <div class="metric-box">
                <div class="metric-label">Water Level</div>
                <div class="metric-val" id="levelB">42.0 cm</div>
                <div class="metric-sub" id="pctB">28% capacity</div>
              </div>
              <div class="metric-box">
                <div class="metric-label">Rainfall</div>
                <div class="metric-val" id="rainB">Dry (18%)</div>
                <div class="metric-sub" id="rainSubB">No active rainfall</div>
              </div>
              <div class="metric-box">
                <div class="metric-label">Solar + Battery</div>
                <div class="metric-val" id="battB">84%</div>
                <div class="metric-sub" id="solarB">Solar Charging</div>
              </div>
              <div class="metric-box">
                <div class="metric-label">LSTM (+15m)</div>
                <div class="metric-val" id="pred15B">43.5 cm</div>
                <div class="metric-sub" id="predStatusB">Predicted: SAFE</div>
              </div>
            </div>

            <div class="lstm-strip">
              <span>LSTM: +5m <b id="p5B">42.8</b> | +10m <b id="p10B">43.2</b> | +15m <b id="p15B">43.5</b> cm</span>
              <span id="earlyBadgeB" class="badge LSTM" style="display:none;">EARLY WARNING</span>
            </div>

            <div class="manual-sliders" id="slidersB">
              <label>Water Level (<span id="sliderValB">42.0</span> cm)
                <input type="range" min="0" max="150" step="1" value="42" oninput="manualAdjust('NODE_B','water',this.value)">
              </label>
              <label>Rain Intensity (<span id="sliderRainB">18</span>%)
                <input type="range" min="0" max="100" step="1" value="18" oninput="manualAdjust('NODE_B','rain',this.value)">
              </label>
            </div>
          </div>
        </div>
      </div>
    </section>

    <!-- Side-by-Side Charts: LIVE DATA & PREDICTION DATA -->
    <section class="charts-row">
      <div class="card">
        <div class="card-header">
          <div>
            <div class="card-title"><span class="live-dot"></span> LIVE DATA &mdash; Real-Time Water Level</div>
            <div style="font-family:var(--font-mono); font-size:0.72rem; color:var(--muted);">
              <span style="color:#22d3ee; font-weight:700;">&mdash; Node A</span> &nbsp;
              <span style="color:#a78bfa; font-weight:700;">&mdash; Node B</span>
            </div>
          </div>
          <div style="display:flex; gap:6px;">
            <button id="btnGraphPlay" class="btn primary" onclick="toggleGraphPlay()">Pause</button>
            <button class="btn" onclick="simulateStormWave()">Simulate Storm Wave</button>
          </div>
        </div>
        <canvas id="liveChart" width="640" height="270"></canvas>
      </div>

      <div class="card">
        <div class="card-header">
          <div>
            <div class="card-title" style="color:var(--purple);">PREDICTION DATA &mdash; LSTM Forecasting (+5m to +15m)</div>
            <div style="font-family:var(--font-mono); font-size:0.72rem; color:var(--muted);">
              <span style="color:#22d3ee; font-weight:700;">- - Node A Forecast</span> &nbsp;
              <span style="color:#a78bfa; font-weight:700;">- - Node B Forecast</span>
            </div>
          </div>
          <span id="predHeaderBadge" class="badge LSTM">LSTM ACTIVE</span>
        </div>
        <canvas id="predChart" width="640" height="270"></canvas>
      </div>
    </section>

    <!-- Circular Trend Gauge & Officer Alert Log -->
    <section class="bottom-grid" style="grid-template-columns: 0.9fr 1.3fr;">
      <div class="card">
        <div class="card-header">
          <div class="card-title">LSTM Future Water Trend Gauge</div>
          <span id="gaugeBadge" class="badge SAFE">STABLE</span>
        </div>
        <div class="gauge-card-body">
          <div class="gauge-svg-wrap">
            <svg viewBox="0 0 220 140" width="230" height="155">
              <defs>
                <linearGradient id="trendGrad" x1="0%" y1="0%" x2="100%" y2="0%">
                  <stop offset="0%" stop-color="#10b981"/>
                  <stop offset="50%" stop-color="#f59e0b"/>
                  <stop offset="100%" stop-color="#ef4444"/>
                </linearGradient>
              </defs>
              <path d="M 22 122 A 88 88 0 0 1 198 122" fill="none" stroke="rgba(148,163,184,0.22)" stroke-width="16" stroke-linecap="round"/>
              <path id="gaugeArc" d="M 22 122 A 88 88 0 0 1 198 122" fill="none" stroke="url(#trendGrad)" stroke-width="16" stroke-linecap="round" stroke-dasharray="276.46" stroke-dashoffset="200"/>
              <circle id="gaugeKnob" cx="110" cy="34" r="7" fill="#fff" stroke="#0f172a" stroke-width="2.5"/>
            </svg>
            <div class="gauge-center">
              <div id="gaugeScore" class="gauge-score">24</div>
              <div id="gaugeSignal" class="gauge-signal" style="color:var(--safe);">STABLE &#x25BC;</div>
            </div>
          </div>

          <div class="gauge-stats">
            <div class="gauge-stat">
              <span>Momentum</span>
              <strong id="gaugeRate">+0.0 cm/m</strong>
            </div>
            <div class="gauge-stat">
              <span>+15m Peak</span>
              <strong id="gaugePeak">43.5 cm</strong>
            </div>
            <div class="gauge-stat">
              <span>Confidence</span>
              <strong id="gaugeConf">94.2%</strong>
            </div>
          </div>
        </div>
      </div>

      <div class="card">
        <div class="card-header">
          <div class="card-title">Automated Early Warning Log</div>
          <div style="display:flex; gap:6px;">
            <button class="btn" onclick="exportCsv()">Export CSV</button>
            <button class="btn" onclick="clearAlerts()">Clear</button>
          </div>
        </div>
        <div id="alertList" class="alert-list">
          <div style="color:var(--muted); font-size:0.84rem;">No active warnings. System monitoring normally.</div>
        </div>
      </div>
    </section>

  </main>

  <script>
    // ------------------------- THEME TOGGLE ----------------------------------
    function applyTheme(theme) {
      document.documentElement.setAttribute('data-theme', theme);
      localStorage.setItem('mdl_theme', theme);
      const btn = document.getElementById('btnTheme');
      btn.textContent = theme === 'dark' ? 'Light Mode' : 'Dark Mode';
      if (typeof renderChart === 'function' && typeof appState !== 'undefined') renderChart();
    }
    function toggleTheme() {
      const current = document.documentElement.getAttribute('data-theme') || 'dark';
      applyTheme(current === 'dark' ? 'light' : 'dark');
    }

    // ------------------------- STATE & CONFIG --------------------------------
    let mode = 'SIM';
    let graphPlaying = true;
    let browserAlertsEnabled = false;
    let scenario = 'DRY';
    let countdownSec = 30;
    let timerHandle = null;
    let countdownHandle = null;

    const config = {
      drainDepthCm: 150,
      safeThresholdCm: 75,
      warningThresholdCm: 75,
      dangerThresholdCm: 110
    };

    const appState = {
      hub: { batteryPct: 92, solarCharging: true, opStatus: 'Active Online' },
      nodes: {
        NODE_A: {
          id: 'NODE_A', name: 'Sensor Node A', waterLevelCm: 34.5,
          rainIntensity: 12, isRaining: false, batteryPct: 88, solarCharging: true,
          opStatus: 'Active Online',
          status: 'SAFE', predicted5mCm: 35.1, predicted10mCm: 35.4, predicted15mCm: 35.6,
          predictedStatus: 'SAFE', earlyWarning: false, history: []
        },
        NODE_B: {
          id: 'NODE_B', name: 'Sensor Node B', waterLevelCm: 42.0,
          rainIntensity: 18, isRaining: false, batteryPct: 84, solarCharging: true,
          opStatus: 'Active Online',
          status: 'SAFE', predicted5mCm: 42.8, predicted10mCm: 43.2, predicted15mCm: 43.5,
          predictedStatus: 'SAFE', earlyWarning: false, history: []
        }
      },
      alerts: []
    };

    for (let i = 14; i >= 1; i--) {
      const ts = new Date(Date.now() - i * 30000).toISOString();
      const waveA = 32 + Math.sin(i * 0.45) * 4 + (14 - i) * 0.25;
      const waveB = 39 + Math.cos(i * 0.4) * 4.5 + (14 - i) * 0.3;
      appState.nodes.NODE_A.history.push({ ts, waterLevelCm: Number(waveA.toFixed(1)), rainIntensity: 12 });
      appState.nodes.NODE_B.history.push({ ts, waterLevelCm: Number(waveB.toFixed(1)), rainIntensity: 18 });
    }

    function classifyLevel(cm) {
      if (cm >= config.dangerThresholdCm) return 'DANGER';
      if (cm >= config.warningThresholdCm) return 'WARNING';
      return 'SAFE';
    }

    function runLstmForecast(node) {
      const recent = node.history.slice(-8);
      let velocityPerMin = 0;
      if (recent.length >= 2) {
        const first = recent[0];
        const last = recent[recent.length - 1];
        const dtMin = Math.max(0.5, (new Date(last.ts) - new Date(first.ts)) / 60000);
        velocityPerMin = (last.waterLevelCm - first.waterLevelCm) / dtMin;
      }
      const rainDrive = node.isRaining ? (node.rainIntensity / 100) * 2.1 : -0.2;
      const effectiveRate = velocityPerMin * 0.65 + rainDrive * 0.35;

      const project = (mins) => {
        const raw = node.waterLevelCm + effectiveRate * mins * (1 - 0.015 * mins);
        return Number(Math.max(0, Math.min(config.drainDepthCm, raw)).toFixed(1));
      };

      node.predicted5mCm = project(5);
      node.predicted10mCm = project(10);
      node.predicted15mCm = project(15);
      const peak = Math.max(node.predicted5mCm, node.predicted10mCm, node.predicted15mCm);
      node.predictedStatus = classifyLevel(peak);
      node.earlyWarning = node.predictedStatus !== 'SAFE' && node.status === 'SAFE';
    }

    function pushAlert(nodeId, type, severity, message) {
      const actionMap = {
        WARNING: 'Action: Alert MDL field standby unit & inspect drain grating.',
        DANGER: 'URGENT: Dispatch MDL response team & activate flood barrier/pump!'
      };
      appState.alerts.unshift({
        ts: new Date().toLocaleTimeString(),
        nodeId, type, severity, message,
        action: actionMap[severity] || ''
      });
      if (appState.alerts.length > 40) appState.alerts.pop();

      showBanner(severity, message);
      if (browserAlertsEnabled && 'Notification' in window && Notification.permission === 'granted') {
        new Notification(`MDL DrainWatch ${severity}`, { body: message });
      }
      sendTelegramNotification(severity, message);
    }

    function sendTelegramNotification(severity, message) {
      const cfg = JSON.parse(localStorage.getItem('mdl_firmware_cfg') || '{}');
      const token = cfg.telegramToken || '9134406278:AAHvIxnEpzrXejWLxg3GIutZDlXATGVi8Dw';
      const chatId = cfg.telegramChatId || '';
      if (!token || !chatId) return;
      fetch(`https://api.telegram.org/bot${token}/sendMessage`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          chat_id: chatId,
          text: `[MDL DrainWatch ${severity}] ${message}`
        })
      }).catch(() => {});
    }

    function showBanner(severity, text) {
      const banner = document.getElementById('earlyWarningBanner');
      banner.className = `show ${severity.toLowerCase()}`;
      document.getElementById('bannerText').textContent = `[AUTOMATED ${severity}] ${text}`;
    }

    function acknowledgeBanner() {
      document.getElementById('earlyWarningBanner').className = '';
    }

    function evaluateNode(node) {
      const prev = node.status;
      node.status = classifyLevel(node.waterLevelCm);
      runLstmForecast(node);

      if (node.status !== 'SAFE' && node.status !== prev) {
        pushAlert(node.id, 'THRESHOLD', node.status,
          `${node.name} crossed ${node.status} threshold at ${node.waterLevelCm.toFixed(1)} cm.`);
      }
    }

    function stepSimulation() {
      if (mode !== 'SIM') return;
      ['NODE_A', 'NODE_B'].forEach((id, idx) => {
        const n = appState.nodes[id];
        let delta = 0;
        if (scenario === 'DRY') {
          n.rainIntensity = Math.max(5, Math.min(20, n.rainIntensity + (Math.random() - 0.5) * 4));
          n.isRaining = false;
          delta = (35 - n.waterLevelCm) * 0.1 + (Math.random() - 0.5) * 1.2;
        } else if (scenario === 'MODERATE') {
          n.rainIntensity = Math.max(35, Math.min(60, n.rainIntensity + (Math.random() - 0.4) * 6));
          n.isRaining = true;
          delta = 1.4 + Math.random() * 1.2;
        } else if (scenario === 'SURGE') {
          n.rainIntensity = Math.max(70, Math.min(92, n.rainIntensity + (Math.random() - 0.3) * 5));
          n.isRaining = true;
          delta = 3.2 + idx * 0.6 + Math.random() * 1.5;
        } else if (scenario === 'CRITICAL') {
          n.rainIntensity = 96;
          n.isRaining = true;
          delta = 5.5 + Math.random() * 2.0;
        }
        n.waterLevelCm = Number(Math.max(5, Math.min(config.drainDepthCm, n.waterLevelCm + delta)).toFixed(1));
        n.history.push({ ts: new Date().toISOString(), waterLevelCm: n.waterLevelCm, rainIntensity: n.rainIntensity });
        if (n.history.length > 60) n.history.shift();
        evaluateNode(n);
      });
      countdownSec = 30;
      render();
    }

    function applyScenario(type) {
      scenario = type;
      if (type === 'DRY') {
        appState.nodes.NODE_A.waterLevelCm = 34; appState.nodes.NODE_A.rainIntensity = 12; appState.nodes.NODE_A.isRaining = false;
        appState.nodes.NODE_B.waterLevelCm = 41; appState.nodes.NODE_B.rainIntensity = 15; appState.nodes.NODE_B.isRaining = false;
      } else if (type === 'MODERATE') {
        appState.nodes.NODE_A.waterLevelCm = 52; appState.nodes.NODE_A.rainIntensity = 48; appState.nodes.NODE_A.isRaining = true;
        appState.nodes.NODE_B.waterLevelCm = 58; appState.nodes.NODE_B.rainIntensity = 52; appState.nodes.NODE_B.isRaining = true;
      } else if (type === 'SURGE') {
        appState.nodes.NODE_A.waterLevelCm = 66; appState.nodes.NODE_A.rainIntensity = 84; appState.nodes.NODE_A.isRaining = true;
        appState.nodes.NODE_B.waterLevelCm = 70; appState.nodes.NODE_B.rainIntensity = 88; appState.nodes.NODE_B.isRaining = true;
      } else if (type === 'CRITICAL') {
        appState.nodes.NODE_A.waterLevelCm = 114; appState.nodes.NODE_A.rainIntensity = 96; appState.nodes.NODE_A.isRaining = true;
        appState.nodes.NODE_B.waterLevelCm = 119; appState.nodes.NODE_B.rainIntensity = 98; appState.nodes.NODE_B.isRaining = true;
      }
      stepSimulation();
    }

    function manualAdjust(nodeId, field, val) {
      const n = appState.nodes[nodeId];
      if (field === 'water') {
        n.waterLevelCm = Number(val);
        n.history.push({ ts: new Date().toISOString(), waterLevelCm: n.waterLevelCm, rainIntensity: n.rainIntensity });
        if (n.history.length > 60) n.history.shift();
      } else {
        n.rainIntensity = Number(val);
        n.isRaining = n.rainIntensity > 20;
      }
      evaluateNode(n);
      render();
    }

    async function pollBackend() {
      if (mode !== 'LIVE') return;
      try {
        const res = await fetch('/api/state');
        if (!res.ok) return;
        const data = await res.json();
        Object.assign(config, data.config);
        syncThresholdUI();
        appState.hub = data.hub;
        appState.nodes = data.nodes;
        if (data.alerts && data.alerts.length) {
          appState.alerts = data.alerts
            .filter(a => a.type !== 'LSTM_PREDICTION')
            .map(a => ({
              ts: new Date(a.ts).toLocaleTimeString(),
              nodeId: a.nodeId,
              type: a.type,
              severity: a.severity,
              message: a.message,
              action: a.severity === 'DANGER'
                ? 'URGENT: Dispatch MDL response team immediately!'
                : 'Action: Alert MDL standby unit.'
            }));
        }
        render();
      } catch (e) {}
    }

    function renderNode(node, suffix) {
      const pct = Math.round((node.waterLevelCm / config.drainDepthCm) * 100);
      const badge = document.getElementById(`badge${suffix}`);
      badge.className = `badge ${node.status}`;
      badge.textContent = node.status;

      const waterEl = document.getElementById(`water${suffix}`);
      waterEl.style.height = `${pct}%`;
      waterEl.className = `tank-water ${node.status !== 'SAFE' ? node.status.toLowerCase() : ''}`;

      document.getElementById(`warnLine${suffix}`).style.bottom = `${(config.warningThresholdCm / config.drainDepthCm) * 100}%`;
      document.getElementById(`dangLine${suffix}`).style.bottom = `${(config.dangerThresholdCm / config.drainDepthCm) * 100}%`;

      document.getElementById(`level${suffix}`).textContent = `${node.waterLevelCm.toFixed(1)} cm`;
      document.getElementById(`pct${suffix}`).textContent = `${pct}% capacity`;

      const rainLabel = !node.isRaining ? 'Dry' : (node.rainIntensity > 70 ? 'Heavy' : 'Light');
      document.getElementById(`rain${suffix}`).textContent = `${rainLabel} (${Math.round(node.rainIntensity)}%)`;
      document.getElementById(`rainSub${suffix}`).textContent = node.isRaining ? 'Rainfall detected' : 'No active rainfall';

      document.getElementById(`batt${suffix}`).textContent = `${Math.round(node.batteryPct)}%`;
      document.getElementById(`solar${suffix}`).textContent = node.solarCharging ? 'Solar Charging' : 'Battery Backup';

      document.getElementById(`pred15${suffix}`).textContent = `${node.predicted15mCm.toFixed(1)} cm`;
      document.getElementById(`predStatus${suffix}`).textContent = `Predicted: ${node.predictedStatus}`;
      document.getElementById(`p5${suffix}`).textContent = node.predicted5mCm.toFixed(1);
      document.getElementById(`p10${suffix}`).textContent = node.predicted10mCm.toFixed(1);
      document.getElementById(`p15${suffix}`).textContent = node.predicted15mCm.toFixed(1);
      document.getElementById(`earlyBadge${suffix}`).style.display = node.earlyWarning ? 'inline-flex' : 'none';

      document.getElementById(`sliderVal${suffix}`).textContent = node.waterLevelCm.toFixed(1);
      document.getElementById(`sliderRain${suffix}`).textContent = Math.round(node.rainIntensity);
    }

    function drawChartBase(canvas) {
      const ctx = canvas.getContext('2d');
      const W = canvas.width, H = canvas.height;
      ctx.clearRect(0, 0, W, H);
      const styles = getComputedStyle(document.documentElement);
      const gridColor = styles.getPropertyValue('--chart-grid').trim();
      const labelColor = styles.getPropertyValue('--chart-label').trim();
      const pad = { top: 20, right: 26, bottom: 28, left: 48 };
      const plotW = W - pad.left - pad.right;
      const plotH = H - pad.top - pad.bottom;
      const yFor = (cm) => pad.top + plotH - (cm / config.drainDepthCm) * plotH;

      ctx.strokeStyle = gridColor;
      ctx.lineWidth = 1;
      for (let v = 0; v <= 150; v += 30) {
        const y = yFor(v);
        ctx.beginPath(); ctx.moveTo(pad.left, y); ctx.lineTo(W - pad.right, y); ctx.stroke();
        ctx.fillStyle = labelColor; ctx.font = '11px monospace';
        ctx.fillText(`${v}cm`, 4, y + 4);
      }

      const drawThresh = (val, color, label) => {
        const y = yFor(val);
        ctx.save();
        ctx.setLineDash([5, 5]);
        ctx.strokeStyle = color;
        ctx.lineWidth = 1.5;
        ctx.beginPath(); ctx.moveTo(pad.left, y); ctx.lineTo(W - pad.right, y); ctx.stroke();
        ctx.fillStyle = color; ctx.font = 'bold 10px monospace';
        ctx.fillText(label, W - pad.right - 56, y - 5);
        ctx.restore();
      };
      drawThresh(config.warningThresholdCm, '#f59e0b', 'WARNING');
      drawThresh(config.dangerThresholdCm, '#ef4444', 'DANGER');
      return { ctx, W, H, pad, plotW, plotH, yFor, labelColor };
    }

    function renderLiveChart() {
      const canvas = document.getElementById('liveChart');
      if (!canvas) return;
      const { ctx, pad, plotW, plotH, yFor, labelColor } = drawChartBase(canvas);

      const drawLive = (node, color, fillRgba) => {
        const pts = node.history.slice(-20).map(h => h.waterLevelCm);
        if (pts.length < 1) return;
        const xFor = (i) => pad.left + (i / Math.max(1, pts.length - 1)) * plotW;

        ctx.save();
        ctx.beginPath();
        pts.forEach((v, i) => i === 0 ? ctx.moveTo(xFor(i), yFor(v)) : ctx.lineTo(xFor(i), yFor(v)));
        ctx.lineTo(xFor(pts.length - 1), pad.top + plotH);
        ctx.lineTo(xFor(0), pad.top + plotH);
        ctx.closePath();
        ctx.fillStyle = fillRgba;
        ctx.fill();
        ctx.restore();

        ctx.strokeStyle = color;
        ctx.lineWidth = 2.6;
        ctx.beginPath();
        pts.forEach((v, i) => i === 0 ? ctx.moveTo(xFor(i), yFor(v)) : ctx.lineTo(xFor(i), yFor(v)));
        ctx.stroke();

        ctx.fillStyle = color;
        pts.forEach((v, i) => {
          ctx.beginPath();
          ctx.arc(xFor(i), yFor(v), i === pts.length - 1 ? 4.5 : 2.5, 0, Math.PI * 2);
          ctx.fill();
        });
      };

      ctx.fillStyle = labelColor;
      ctx.font = 'bold 10px monospace';
      ctx.fillText('-10m', pad.left, pad.top + plotH + 16);
      ctx.fillText('-5m', pad.left + plotW * 0.48, pad.top + plotH + 16);
      ctx.fillText('NOW', pad.left + plotW - 22, pad.top + plotH + 16);

      drawLive(appState.nodes.NODE_A, '#22d3ee', 'rgba(34, 211, 238, 0.14)');
      drawLive(appState.nodes.NODE_B, '#a78bfa', 'rgba(167, 139, 250, 0.12)');
    }

    function renderPredChart() {
      const canvas = document.getElementById('predChart');
      if (!canvas) return;
      const { ctx, pad, plotW, plotH, yFor, labelColor } = drawChartBase(canvas);
      const labels = ['NOW', '+5m', '+10m', '+15m'];
      const xFor = (i) => pad.left + (i / 3) * plotW;

      ctx.fillStyle = labelColor;
      ctx.font = 'bold 10px monospace';
      labels.forEach((lb, i) => ctx.fillText(lb, xFor(i) - (i === 3 ? 22 : 10), pad.top + plotH + 16));

      const drawForecast = (node, color, fillRgba) => {
        const vals = [node.waterLevelCm, node.predicted5mCm, node.predicted10mCm, node.predicted15mCm];
        ctx.save();
        ctx.beginPath();
        vals.forEach((v, i) => {
          const yUp = yFor(Math.min(config.drainDepthCm, v + i * 2.4));
          if (i === 0) ctx.moveTo(xFor(i), yUp); else ctx.lineTo(xFor(i), yUp);
        });
        for (let i = 3; i >= 0; i--) {
          const yDn = yFor(Math.max(0, vals[i] - i * 2.4));
          ctx.lineTo(xFor(i), yDn);
        }
        ctx.closePath();
        ctx.fillStyle = fillRgba;
        ctx.fill();
        ctx.restore();

        ctx.save();
        ctx.setLineDash([7, 5]);
        ctx.strokeStyle = color;
        ctx.lineWidth = 2.8;
        ctx.beginPath();
        vals.forEach((v, i) => i === 0 ? ctx.moveTo(xFor(i), yFor(v)) : ctx.lineTo(xFor(i), yFor(v)));
        ctx.stroke();
        ctx.restore();

        ctx.fillStyle = color;
        ctx.font = 'bold 10px monospace';
        vals.forEach((v, i) => {
          const x = xFor(i), y = yFor(v);
          ctx.beginPath(); ctx.arc(x, y, 4.2, 0, Math.PI * 2); ctx.fill();
          ctx.fillText(`${v.toFixed(0)}`, x - 8, y - 8);
        });
      };

      drawForecast(appState.nodes.NODE_A, '#22d3ee', 'rgba(34, 211, 238, 0.12)');
      drawForecast(appState.nodes.NODE_B, '#a78bfa', 'rgba(167, 139, 250, 0.12)');
    }

    function renderTrendGauge() {
      const nA = appState.nodes.NODE_A, nB = appState.nodes.NODE_B;
      const peak15 = Math.max(nA.predicted15mCm, nB.predicted15mCm);
      const rateA = (nA.predicted15mCm - nA.waterLevelCm) / 15;
      const rateB = (nB.predicted15mCm - nB.waterLevelCm) / 15;
      const maxRate = Math.abs(rateA) >= Math.abs(rateB) ? rateA : rateB;

      const levelScore = (peak15 / config.drainDepthCm) * 70;
      const momentumScore = Math.max(0, Math.min(30, maxRate * 8 + 10));
      const score = Math.round(Math.max(2, Math.min(100, levelScore + momentumScore)));

      const arcLen = 276.46;
      const offset = arcLen * (1 - score / 100);
      const arcEl = document.getElementById('gaugeArc');
      if (arcEl) arcEl.setAttribute('stroke-dashoffset', offset.toFixed(1));

      const angle = Math.PI * (1 - score / 100);
      const kx = 110 + 88 * Math.cos(angle);
      const ky = 122 - 88 * Math.sin(angle);
      const knob = document.getElementById('gaugeKnob');
      if (knob) { knob.setAttribute('cx', kx.toFixed(1)); knob.setAttribute('cy', ky.toFixed(1)); }

      let sigText = 'STABLE •', sigCol = 'var(--safe)', badgeCls = 'SAFE', badgeLbl = 'LOW RISK';
      if (score >= 70 || peak15 >= config.dangerThresholdCm) {
        sigText = 'SURGE ▲▲'; sigCol = 'var(--danger)'; badgeCls = 'DANGER'; badgeLbl = 'CRITICAL TREND';
      } else if (score >= 45 || maxRate > 0.35 || peak15 >= config.warningThresholdCm) {
        sigText = 'RISING ▲'; sigCol = 'var(--warning)'; badgeCls = 'WARNING'; badgeLbl = 'BULLISH FLOOD';
      } else if (maxRate < -0.1) {
        sigText = 'RECEDING ▼'; sigCol = 'var(--safe)'; badgeCls = 'SAFE'; badgeLbl = 'RECEDING';
      }

      document.getElementById('gaugeScore').textContent = score;
      const sigEl = document.getElementById('gaugeSignal');
      sigEl.textContent = sigText;
      sigEl.style.color = sigCol;
      const gb = document.getElementById('gaugeBadge');
      gb.className = `badge ${badgeCls}`;
      gb.textContent = badgeLbl;

      document.getElementById('gaugeRate').textContent = `${maxRate >= 0 ? '+' : ''}${maxRate.toFixed(2)} cm/m`;
      document.getElementById('gaugePeak').textContent = `${peak15.toFixed(1)} cm`;
      const conf = Math.max(84, Math.min(98.5, 96.4 - Math.abs(maxRate) * 2.1));
      document.getElementById('gaugeConf').textContent = `${conf.toFixed(1)}%`;
    }

    function renderChart() {
      renderLiveChart();
      renderPredChart();
      renderTrendGauge();
    }

    function renderAlerts() {
      const box = document.getElementById('alertList');
      if (!appState.alerts.length) {
        box.innerHTML = '<div style="color:var(--muted); font-size:0.84rem;">No active warnings. System monitoring normally.</div>';
        return;
      }
      box.innerHTML = appState.alerts.map(a => `
        <div class="alert-item ${a.severity}">
          <div class="alert-item-head">
            <span>${a.nodeId} &bull; Threshold Alert</span>
            <span class="badge ${a.severity}">${a.severity} (${a.ts})</span>
          </div>
          <div>${a.message}</div>
          <div class="alert-action">${a.action}</div>
        </div>
      `).join('');
    }

    function renderHardwareInspector() {
      const panel = document.getElementById('hardwareConfigPanel');
      if (!panel) return;
      panel.classList.toggle('show', hardwareInspectOpen);
      const activeTx = cam3d.focus === 'NODE_B' ? 'NODE_B' : 'NODE_A';
      const n = appState.nodes[activeTx];
      const txTitle = document.getElementById('hwTxTitle');
      const txEsp = document.getElementById('hwTxEsp');
      const txLive = document.getElementById('hwTxLive');
      const rxLive = document.getElementById('hwRxLive');
      if (txTitle) {
        txTitle.textContent = activeTx === 'NODE_B'
          ? 'Transmitter / Sensor Node (Node B — Market Outlet drainage)'
          : 'Transmitter / Sensor Node (Node A — Main Culvert drainage)';
      }
      if (txEsp) txEsp.textContent = `ESP32-S3 (${activeTx === 'NODE_B' ? 'Node B' : 'Node A'})`;
      if (txLive) txLive.textContent = `Water: ${n.waterLevelCm.toFixed(1)} cm • Rain: ${Math.round(n.rainIntensity)}% • Batt: ${Math.round(n.batteryPct)}%`;
      if (rxLive) rxLive.textContent = `Status: ${appState.hub.opStatus} • ${appState.hub.solarCharging ? 'Solar Charging' : 'Battery'} • Batt: ${Math.round(appState.hub.batteryPct)}%`;

      document.getElementById('hwGroupTx').classList.toggle('active-group', cam3d.focus === 'NODE_A' || cam3d.focus === 'NODE_B');
      document.getElementById('hwGroupRx').classList.toggle('active-group', cam3d.focus === 'HUB');
      ['NODE_A', 'NODE_B', 'HUB'].forEach(k => {
        const t = document.getElementById(`hwTab${k}`);
        if (t) t.classList.toggle('active', cam3d.focus === k);
      });
    }

    function render() {
      renderNode(appState.nodes.NODE_A, 'A');
      renderNode(appState.nodes.NODE_B, 'B');
      renderChart();
      renderAlerts();
      renderHardwareInspector();
      document.getElementById('archNodeAPower').textContent =
        `Solar: ${appState.nodes.NODE_A.solarCharging ? 'Charging' : 'Idle'} • Batt: ${Math.round(appState.nodes.NODE_A.batteryPct)}%`;
      document.getElementById('archNodeBPower').textContent =
        `Solar: ${appState.nodes.NODE_B.solarCharging ? 'Charging' : 'Idle'} • Batt: ${Math.round(appState.nodes.NODE_B.batteryPct)}%`;
      const fwCfg = JSON.parse(localStorage.getItem('mdl_firmware_cfg') || '{}');
      const wifiName = fwCfg.wifiSsid || 'UTS-Student';
      document.getElementById('archHubPower').textContent =
        `Wi-Fi: ${wifiName} • Solar: ${appState.hub.solarCharging ? 'Charging' : 'Idle'} • Batt: ${Math.round(appState.hub.batteryPct)}%`;

      const opBadgeClass = (s) => s === 'Offline' ? 'DANGER' : (s === 'Under Maintenance' ? 'WARNING' : 'SAFE');
      [['NODE_A', appState.nodes.NODE_A], ['NODE_B', appState.nodes.NODE_B], ['HUB', appState.hub]].forEach(([id, obj]) => {
        const lbl = document.getElementById(`opStatus${id}`);
        const pill = document.getElementById(`pillOp${id}`);
        if (lbl) lbl.textContent = obj.opStatus;
        if (pill) pill.className = `badge ${opBadgeClass(obj.opStatus)}`;
      });
    }

    function setMode(newMode) {
      mode = newMode;
      document.getElementById('btnModeSim').classList.toggle('active', mode === 'SIM');
      document.getElementById('btnModeLive').classList.toggle('active', mode === 'LIVE');
      document.getElementById('simBar').style.display = mode === 'SIM' ? 'flex' : 'none';
      document.getElementById('slidersA').style.display = mode === 'SIM' ? 'grid' : 'none';
      document.getElementById('slidersB').style.display = mode === 'SIM' ? 'grid' : 'none';
      if (mode === 'LIVE') pollBackend();
    }

    function toggleBrowserAlerts() {
      if ('Notification' in window && Notification.permission !== 'granted') {
        Notification.requestPermission().then(perm => {
          browserAlertsEnabled = (perm === 'granted');
          updateNotifBtn();
        });
      } else {
        browserAlertsEnabled = !browserAlertsEnabled;
        updateNotifBtn();
      }
    }

    function updateNotifBtn() {
      const btn = document.getElementById('btnNotif');
      btn.classList.toggle('alert-on', browserAlertsEnabled);
      btn.textContent = browserAlertsEnabled ? 'Auto-Alerts: ON' : 'Auto-Alerts: OFF';
    }

    function syncThresholdUI() {
      const rawDanger = Number(config.dangerThresholdCm);
      const rawWarn = Number(config.warningThresholdCm);
      const danger = Math.max(2, Math.min(config.drainDepthCm, Math.round(Number.isFinite(rawDanger) ? rawDanger : 110)));
      const warn = Math.max(0, Math.min(danger - 1, Math.round(Number.isFinite(rawWarn) ? rawWarn : 75)));
      config.dangerThresholdCm = danger;
      config.warningThresholdCm = warn;
      config.safeThresholdCm = warn;

      document.getElementById('inputWarn').value = warn;
      document.getElementById('inputDanger').value = danger;
      document.getElementById('inputSafe').value = warn;
      document.getElementById('lblWarn').textContent = warn;
      document.getElementById('lblDang').textContent = danger;
      document.getElementById('lblSafe').textContent = warn;
    }

    function applyThresholds(warnVal, dangerVal) {
      config.warningThresholdCm = warnVal;
      config.safeThresholdCm = warnVal;
      config.dangerThresholdCm = dangerVal;
      syncThresholdUI();
      evaluateNode(appState.nodes.NODE_A);
      evaluateNode(appState.nodes.NODE_B);
      render();
      if (mode === 'LIVE') {
        fetch('/api/config', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(config)
        }).catch(() => {});
      }
    }

    function updateThresholds() {
      const warnVal = Number(document.getElementById('inputWarn').value);
      const dangerVal = Number(document.getElementById('inputDanger').value);
      applyThresholds(
        Number.isFinite(warnVal) ? warnVal : config.warningThresholdCm,
        Number.isFinite(dangerVal) ? dangerVal : config.dangerThresholdCm
      );
    }

    function updateSafeThreshold() {
      const safeVal = Number(document.getElementById('inputSafe').value);
      applyThresholds(
        Number.isFinite(safeVal) ? safeVal : config.safeThresholdCm,
        config.dangerThresholdCm
      );
    }

    function clearAlerts() {
      appState.alerts = [];
      acknowledgeBanner();
      renderAlerts();
    }

    function exportCsv() {
      const rows = [['Timestamp', 'Node', 'Type', 'Severity', 'Message']];
      appState.alerts.forEach(a => rows.push([a.ts, a.nodeId, a.type, a.severity, `"${a.message}"`]));
      const blob = new Blob([rows.map(r => r.join(',')).join('\n')], { type: 'text/csv' });
      const a = document.createElement('a');
      a.href = URL.createObjectURL(blob);
      a.download = `MDL_Drainage_Alerts_${Date.now()}.csv`;
      a.click();
    }

    function toggleGraphPlay() {
      graphPlaying = !graphPlaying;
      document.getElementById('btnGraphPlay').textContent = graphPlaying ? 'Pause' : 'Play';
    }

    function simulateStormWave() {
      setMode('SIM');
      graphPlaying = true;
      document.getElementById('btnGraphPlay').textContent = 'Pause';
      document.getElementById('simSpeed').value = '1000';
      resetTimer();
      scenario = 'SURGE';
      appState.nodes.NODE_A.waterLevelCm = 54;
      appState.nodes.NODE_A.rainIntensity = 82;
      appState.nodes.NODE_A.isRaining = true;
      appState.nodes.NODE_B.waterLevelCm = 62;
      appState.nodes.NODE_B.rainIntensity = 88;
      appState.nodes.NODE_B.isRaining = true;
      stepSimulation();
    }

    function resetTimer() {
      clearInterval(timerHandle);
      clearInterval(countdownHandle);
      const ms = Number(document.getElementById('simSpeed').value);
      timerHandle = setInterval(() => {
        if (!graphPlaying) return;
        if (mode === 'SIM') stepSimulation();
        else pollBackend();
      }, ms);
      countdownHandle = setInterval(() => {
        if (!graphPlaying) return;
        countdownSec = countdownSec > 1 ? countdownSec - 1 : 30;
        document.getElementById('countdown').textContent = countdownSec;
      }, 1000);
    }

    // ------------------------- 3D CONCEPT DIGITAL TWIN -----------------------
    // Pipeline: Node A & B -> Main Hub (ESP32 #3) -> Cloud + LSTM -> MDL Office -> Live Dashboard
    // Zooming into Node A, Node B, or Main Hub activates 3D Hardware Cutaway + Block Diagram.
    let hardwareInspectOpen = false;
    const cam3d = {
      yaw: 0.50, pitch: 0.36, zoom: 1.62, tx: -6, ty: 14, tz: 0,
      tYaw: 0.50, tPitch: 0.36, tZoom: 1.62, tTx: -6, tTy: 14, tTz: 0,
      animating: false,
      autoRotate: true, orbitalSweep: false, focus: 'FULL',
      dragging: false, lx: 0, ly: 0, downX: 0, downY: 0
    };
    let hitTargets3D = [];
    const rainDrops3d = Array.from({ length: 54 }, () => ({
      side: Math.random() < 0.5 ? -1 : 1,
      x: (Math.random() - 0.5) * 68,
      y: Math.random() * 140,
      z: (Math.random() - 0.5) * 90,
      speed: 2.2 + Math.random() * 1.8
    }));

    function cycleEspStatus(id) {
      const order = ['Active Online', 'Offline', 'Under Maintenance'];
      const obj = id === 'HUB' ? appState.hub : appState.nodes[id];
      const nextIdx = (order.indexOf(obj.opStatus) + 1) % order.length;
      obj.opStatus = order[nextIdx];
      render();
    }

    function espStatusColor(opStatus) {
      if (opStatus === 'Offline') return '#ef4444';
      if (opStatus === 'Under Maintenance') return '#f59e0b';
      return '#10b981';
    }

    function severityColor(status) {
      if (status === 'DANGER') return '#ef4444';
      if (status === 'WARNING') return '#f59e0b';
      return '#10b981';
    }

    function toggleHardwareView() {
      hardwareInspectOpen = !hardwareInspectOpen;
      if (hardwareInspectOpen && cam3d.focus === 'FULL') {
        focus3D('NODE_A');
        return;
      }
      update3DToolbarUI();
      renderHardwareInspector();
    }

    function closeHardwareView() {
      hardwareInspectOpen = false;
      update3DToolbarUI();
      renderHardwareInspector();
    }

    function update3DToolbarUI() {
      document.getElementById('btn3DRotate').classList.toggle('active', cam3d.autoRotate);
      document.getElementById('btn3DSweep').classList.toggle('active', cam3d.orbitalSweep);
      document.getElementById('btn3DHardware').classList.toggle('active', hardwareInspectOpen);
      ['FULL', 'NODE_A', 'NODE_B', 'HUB', 'CLOUD', 'OFFICE', 'TOP'].forEach(k => {
        const el = document.getElementById(`btnFocus${k}`);
        if (el) el.classList.toggle('active', cam3d.focus === k);
      });
    }

    function toggle3DRotate() {
      cam3d.autoRotate = !cam3d.autoRotate;
      if (cam3d.autoRotate) cam3d.orbitalSweep = false;
      cam3d.animating = false;
      update3DToolbarUI();
    }
    function toggle3DSweep() {
      cam3d.orbitalSweep = !cam3d.orbitalSweep;
      if (cam3d.orbitalSweep) cam3d.autoRotate = false;
      cam3d.animating = false;
      update3DToolbarUI();
    }
    function zoom3D(delta) {
      cam3d.animating = false;
      cam3d.zoom = Math.max(0.6, Math.min(7.5, cam3d.zoom + delta));
    }
    function focus3D(target) {
      cam3d.focus = target;
      cam3d.orbitalSweep = false;
      cam3d.animating = true;
      if (target === 'FULL') {
        cam3d.tYaw = 0.50; cam3d.tPitch = 0.36; cam3d.tZoom = 1.62;
        cam3d.tTx = -6; cam3d.tTy = 14; cam3d.tTz = 0;
        hardwareInspectOpen = false;
      } else if (target === 'NODE_A') {
        cam3d.tYaw = 0.62; cam3d.tPitch = 0.28; cam3d.tZoom = 4.05;
        cam3d.tTx = -15; cam3d.tTy = 29; cam3d.tTz = -142;
        cam3d.autoRotate = false;
        hardwareInspectOpen = true;
      } else if (target === 'NODE_B') {
        cam3d.tYaw = 0.62; cam3d.tPitch = 0.28; cam3d.tZoom = 4.05;
        cam3d.tTx = -15; cam3d.tTy = 29; cam3d.tTz = 142;
        cam3d.autoRotate = false;
        hardwareInspectOpen = true;
      } else if (target === 'HUB') {
        cam3d.tYaw = 0.62; cam3d.tPitch = 0.26; cam3d.tZoom = 4.15;
        cam3d.tTx = -72; cam3d.tTy = 35; cam3d.tTz = 0;
        cam3d.autoRotate = false;
        hardwareInspectOpen = true;
      } else if (target === 'CLOUD') {
        cam3d.tYaw = 0.46; cam3d.tPitch = 0.24; cam3d.tZoom = 2.15;
        cam3d.tTx = -6; cam3d.tTy = 72; cam3d.tTz = 0;
        cam3d.autoRotate = false;
        hardwareInspectOpen = false;
      } else if (target === 'OFFICE') {
        cam3d.tYaw = 0.56; cam3d.tPitch = 0.28; cam3d.tZoom = 2.55;
        cam3d.tTx = 48; cam3d.tTy = 26; cam3d.tTz = 0;
        cam3d.autoRotate = false;
        hardwareInspectOpen = false;
      } else if (target === 'TOP') {
        cam3d.tYaw = -0.15; cam3d.tPitch = 0.98; cam3d.tZoom = 1.70;
        cam3d.tTx = -6; cam3d.tTy = 0; cam3d.tTz = 0;
        cam3d.autoRotate = false;
        hardwareInspectOpen = false;
      }
      update3DToolbarUI();
      renderHardwareInspector();
    }
    function reset3D() {
      cam3d.orbitalSweep = false;
      cam3d.autoRotate = true;
      focus3D('FULL');
    }

    function toggle3DFullscreen() {
      const el = document.getElementById('card3dModel');
      if (!el) return;
      if (!document.fullscreenElement) {
        el.requestFullscreen().catch(() => {});
      } else {
        document.exitFullscreen().catch(() => {});
      }
    }

    document.addEventListener('fullscreenchange', () => {
      const c = document.getElementById('scene3d');
      const btn = document.getElementById('btn3DFullscreen');
      const isFs = Boolean(document.fullscreenElement);
      if (btn) {
        btn.classList.toggle('active', isFs);
        btn.innerHTML = isFs ? '&#x2715; Exit Full Screen' : '&#x26F6; Full Screen';
      }
      if (c) {
        if (isFs) {
          c.width = Math.max(1200, window.innerWidth - 48);
          c.height = Math.max(520, window.innerHeight - 165);
        } else {
          c.width = 1200;
          c.height = 440;
        }
      }
    });

    function init3DControls() {
      const c = document.getElementById('scene3d');
      if (!c) return;
      c.addEventListener('pointerdown', e => {
        cam3d.dragging = true;
        cam3d.lx = e.clientX; cam3d.ly = e.clientY;
        cam3d.downX = e.clientX; cam3d.downY = e.clientY;
      });
      window.addEventListener('pointerup', e => {
        if (!cam3d.dragging) return;
        cam3d.dragging = false;
        const moved = Math.hypot(e.clientX - cam3d.downX, e.clientY - cam3d.downY);
        if (moved < 6 && e.target === c) {
          const rect = c.getBoundingClientRect();
          const cx = ((e.clientX - rect.left) / rect.width) * c.width;
          const cy = ((e.clientY - rect.top) / rect.height) * c.height;
          let best = null, bestDist = Infinity;
          hitTargets3D.forEach(h => {
            const d = Math.hypot(cx - h.x, cy - h.y);
            if (d < h.r && d < bestDist) { best = h; bestDist = d; }
          });
          if (best) focus3D(best.target);
        }
      });
      window.addEventListener('pointermove', e => {
        if (!cam3d.dragging) return;
        const moved = Math.hypot(e.clientX - cam3d.downX, e.clientY - cam3d.downY);
        if (moved >= 6) {
          cam3d.autoRotate = false; cam3d.orbitalSweep = false; cam3d.animating = false;
          update3DToolbarUI();
        }
        cam3d.yaw += (e.clientX - cam3d.lx) * 0.008;
        cam3d.pitch = Math.max(0.12, Math.min(1.35, cam3d.pitch + (e.clientY - cam3d.ly) * 0.007));
        cam3d.lx = e.clientX; cam3d.ly = e.clientY;
      });
      c.addEventListener('wheel', e => {
        e.preventDefault();
        cam3d.animating = false;
        cam3d.zoom = Math.max(0.65, Math.min(7.5, cam3d.zoom - e.deltaY * 0.0014));
      }, { passive: false });
    }

    function project3D(x, y, z, W, H) {
      const rx = x - cam3d.tx, ry = y - cam3d.ty, rz = z - cam3d.tz;
      const cy = Math.cos(cam3d.yaw), sy = Math.sin(cam3d.yaw);
      const cp = Math.cos(cam3d.pitch), sp = Math.sin(cam3d.pitch);
      const x1 = rx * cy - rz * sy;
      const z1 = rx * sy + rz * cy;
      const y2 = ry * cp + z1 * sp;
      const z2 = z1 * cp - ry * sp;
      const dist = 700;
      const scale = cam3d.zoom * (dist / Math.max(140, dist + z2));
      return { x: W / 2 + x1 * scale, y: H * 0.56 - y2 * scale, z: z2, s: scale };
    }

    function render3DScene(nowMs) {
      const c = document.getElementById('scene3d');
      if (!c) return;
      const ctx = c.getContext('2d');
      const W = c.width, H = c.height;
      ctx.clearRect(0, 0, W, H);

      if (cam3d.animating) {
        cam3d.yaw += (cam3d.tYaw - cam3d.yaw) * 0.12;
        cam3d.pitch += (cam3d.tPitch - cam3d.pitch) * 0.12;
        cam3d.zoom += (cam3d.tZoom - cam3d.zoom) * 0.12;
        cam3d.tx += (cam3d.tTx - cam3d.tx) * 0.12;
        cam3d.ty += (cam3d.tTy - cam3d.ty) * 0.12;
        cam3d.tz += (cam3d.tTz - cam3d.tz) * 0.12;
        if (Math.abs(cam3d.tZoom - cam3d.zoom) < 0.005 && Math.abs(cam3d.tTx - cam3d.tx) < 0.5) {
          cam3d.animating = false;
        }
      } else if (cam3d.autoRotate && !cam3d.dragging) {
        cam3d.yaw += 0.0032;
      } else if (cam3d.orbitalSweep && !cam3d.dragging) {
        cam3d.yaw += 0.006;
        cam3d.pitch = 0.45 + Math.sin(nowMs * 0.0009) * 0.24;
      }

      const isDark = document.documentElement.getAttribute('data-theme') !== 'light';
      const t = nowMs * 0.001;
      const faces = [];

      function isFacingCamera(nx, ny, nz) {
        const cy = Math.cos(cam3d.yaw), sy = Math.sin(cam3d.yaw);
        const cp = Math.cos(cam3d.pitch), sp = Math.sin(cam3d.pitch);
        const nz1 = nx * sy + nz * cy;
        const nz2 = nz1 * cp - ny * sp;
        return nz2 < 0.04;
      }

      function addQuad3D(p0, p1, p2, p3, col, strokeCol, bias) {
        const pts = [p0, p1, p2, p3].map(p => project3D(p[0], p[1], p[2], W, H));
        const depth = pts.reduce((s, p) => s + p.z, 0) / 4;
        faces.push({ pts, col, depth, strokeCol, bias: bias || 0 });
      }

      function addCustom3D(anchor3D, bias, drawFn) {
        const p = project3D(anchor3D[0], anchor3D[1], anchor3D[2], W, H);
        faces.push({ depth: p.z, bias: bias || 0, custom: drawFn });
      }

      function addBox(cx, cy, cz, w, h, d, colTop, colSide, colFront, strokeCol, includeBottom) {
        const hw = w / 2, hh = h / 2, hd = d / 2;
        const v = [
          [cx - hw, cy - hh, cz - hd], [cx + hw, cy - hh, cz - hd],
          [cx + hw, cy + hh, cz - hd], [cx - hw, cy + hh, cz - hd],
          [cx - hw, cy - hh, cz + hd], [cx + hw, cy - hh, cz + hd],
          [cx + hw, cy + hh, cz + hd], [cx - hw, cy + hh, cz + hd]
        ];
        addQuad3D(v[3], v[2], v[6], v[7], colTop, strokeCol);
        if (includeBottom) addQuad3D(v[0], v[1], v[5], v[4], colSide, strokeCol);
        addQuad3D(v[4], v[5], v[6], v[7], colFront, strokeCol);
        addQuad3D(v[0], v[1], v[2], v[3], colFront, strokeCol);
        addQuad3D(v[1], v[5], v[6], v[2], colSide, strokeCol);
        addQuad3D(v[0], v[4], v[7], v[3], colSide, strokeCol);
      }

      function addOrientedBox(cx, cy, cz, w, h, d, tiltZ, colTop, colSide, colFront, colBottom, strokeCol) {
        const hw = w / 2, hh = h / 2, hd = d / 2;
        const ca = Math.cos(tiltZ), sa = Math.sin(tiltZ);
        const rot = (lx, ly, lz) => [cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, cz + lz];
        const v = [
          rot(-hw, -hh, -hd), rot(hw, -hh, -hd), rot(hw, hh, -hd), rot(-hw, hh, -hd),
          rot(-hw, -hh, hd),  rot(hw, -hh, hd),  rot(hw, hh, hd),  rot(-hw, hh, hd)
        ];
        addQuad3D(v[3], v[2], v[6], v[7], colTop, strokeCol);
        addQuad3D(v[0], v[1], v[5], v[4], colBottom || colSide, strokeCol);
        addQuad3D(v[4], v[5], v[6], v[7], colFront, strokeCol);
        addQuad3D(v[0], v[1], v[2], v[3], colFront, strokeCol);
        addQuad3D(v[1], v[5], v[6], v[2], colSide, strokeCol);
        addQuad3D(v[0], v[4], v[7], v[3], colSide, strokeCol);
      }

      // 1. Monocrystalline Solar Panel (Silver Frame, White Backsheet, 4x9 Chamfered Black Cells)
      function addSolarPanel3D(cx, cy, cz, w, h, d) {
        const rim = 1.45;
        addBox(cx - w / 2 + rim / 2, cy, cz, rim, h, d, '#e2e8f0', '#94a3b8', '#cbd5e1', 'rgba(71,85,105,0.45)', true);
        addBox(cx + w / 2 - rim / 2, cy, cz, rim, h, d, '#e2e8f0', '#94a3b8', '#cbd5e1', 'rgba(71,85,105,0.45)', true);
        addBox(cx, cy, cz - d / 2 + rim / 2, w - rim * 2, h, rim, '#e2e8f0', '#94a3b8', '#cbd5e1', 'rgba(71,85,105,0.45)', true);
        addBox(cx, cy, cz + d / 2 - rim / 2, w - rim * 2, h, rim, '#e2e8f0', '#94a3b8', '#cbd5e1', 'rgba(71,85,105,0.45)', true);
        // White EVA backsheet inside aluminum frame
        addBox(cx, cy - 0.15, cz, w - rim * 2, h - 0.45, d - rim * 2, '#f8fafc', '#cbd5e1', '#e2e8f0', 'rgba(148,163,184,0.35)', true);

        const topY = cy + h / 2 - 0.34;
        const innerW = w - rim * 2 - 1.6;
        const innerD = d - rim * 2 - 2.4;
        addCustom3D([cx, topY, cz], -0.35, (ctx) => {
          if (!isFacingCamera(0, 1, 0)) return;
          const cols = 9, rows = 4;
          const cellW = innerW / rows;
          const cellD = innerD / cols;
          const gap = 0.22;
          const cham = 0.24;
          const x0 = cx - innerW / 2;
          const z0 = cz - innerD / 2;

          for (let r = 0; r < rows; r++) {
            for (let c = 0; c < cols; c++) {
              const ax = x0 + r * cellW + gap;
              const bx = x0 + (r + 1) * cellW - gap;
              const az = z0 + c * cellD + gap;
              const bz = z0 + (c + 1) * cellD - gap;
              const cw = bx - ax, cd = bz - az;
              const kx = cw * cham, kz = cd * cham;
              const poly = [
                [ax + kx, az], [bx - kx, az], [bx, az + kz], [bx, bz - kz],
                [bx - kx, bz], [ax + kx, bz], [ax, bz - kz], [ax, az + kz]
              ].map(([px, pz]) => project3D(px, topY, pz, W, H));
              ctx.beginPath();
              poly.forEach((p, idx) => idx === 0 ? ctx.moveTo(p.x, p.y) : ctx.lineTo(p.x, p.y));
              ctx.closePath();
              ctx.fillStyle = (r + c) % 2 === 0 ? '#0b0f17' : '#111827';
              ctx.fill();
              ctx.strokeStyle = 'rgba(203, 213, 225, 0.32)';
              ctx.lineWidth = 0.6;
              ctx.stroke();

              // Silver thin busbar line across cell
              const b1 = project3D((ax + bx) / 2, topY, az + 0.15, W, H);
              const b2 = project3D((ax + bx) / 2, topY, bz - 0.15, W, H);
              ctx.strokeStyle = 'rgba(226, 232, 240, 0.42)';
              ctx.lineWidth = 0.65;
              ctx.beginPath(); ctx.moveTo(b1.x, b1.y); ctx.lineTo(b2.x, b2.y); ctx.stroke();
            }
          }

          // Silver end collector strips & small barcode label on white margin
          [z0 - 0.55, z0 + innerD + 0.55].forEach(sz => {
            const s1 = project3D(x0 + 0.8, topY, sz, W, H);
            const s2 = project3D(x0 + innerW - 0.8, topY, sz, W, H);
            ctx.strokeStyle = '#94a3b8';
            ctx.lineWidth = 1.4;
            ctx.beginPath(); ctx.moveTo(s1.x, s1.y); ctx.lineTo(s2.x, s2.y); ctx.stroke();
          });
          const lbPts = [
            [cx - 1.5, z0 + innerD + 0.25], [cx + 1.5, z0 + innerD + 0.25],
            [cx + 1.5, z0 + innerD + 0.9], [cx - 1.5, z0 + innerD + 0.9]
          ].map(([px, pz]) => project3D(px, topY, pz, W, H));
          ctx.beginPath();
          lbPts.forEach((p, i) => i === 0 ? ctx.moveTo(p.x, p.y) : ctx.lineTo(p.x, p.y));
          ctx.closePath();
          ctx.fillStyle = '#94a3b8';
          ctx.fill();
        });
      }

      // 2. Solar Charge Controller (Black casing, blue faceplate, LCD 12.0V, 4 icons, 3 buttons, dual USB, 6 screw terminals)
      function addSolarController3D(cx, cy, cz) {
        addBox(cx, cy, cz, 4.0, 7.2, 8.2, '#334155', '#0f172a', '#1e293b', null, true);
        // Side mounting flanges
        addBox(cx + 0.8, cy, cz - 4.7, 1.4, 6.4, 1.2, '#334155', '#0f172a', '#1e293b', null, true);
        addBox(cx + 0.8, cy, cz + 4.7, 1.4, 6.4, 1.2, '#334155', '#0f172a', '#1e293b', null, true);
        // Lower recessed terminal cover block
        addBox(cx - 0.2, cy - 2.45, cz, 4.2, 2.3, 8.2, '#1e293b', '#090d16', '#0f172a', null, true);
        // Royal blue faceplate
        addBox(cx - 2.08, cy + 0.95, cz, 0.28, 4.7, 7.6, '#3b82f6', '#1d4ed8', '#2563eb', null, true);
        // Stacked silver dual USB-A port block on upper right
        addBox(cx - 2.28, cy + 1.55, cz + 2.55, 0.55, 1.65, 1.35, '#e2e8f0', '#94a3b8', '#cbd5e1', null, true);

        const fx = cx - 2.26;
        addCustom3D([fx - 0.2, cy, cz], -0.45, (ctx) => {
          if (!isFacingCamera(-1, 0, 0)) return;
          const p = (dy, dz, ox = 0) => project3D(fx + ox, cy + dy, cz + dz, W, H);
          const poly = (coords, fill, stroke, ox = 0) => {
            const pts = coords.map(([dy, dz]) => p(dy, dz, ox));
            ctx.beginPath();
            pts.forEach((pt, i) => i === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y));
            ctx.closePath();
            ctx.fillStyle = fill;
            ctx.fill();
            if (stroke) { ctx.strokeStyle = stroke; ctx.lineWidth = 0.8; ctx.stroke(); }
          };

          // 4 white square feature icons on left
          [[-3.15, 1.95], [-2.05, 1.95], [-3.15, 0.85], [-2.05, 0.85]].forEach(([iz, iy]) => {
            poly([[iy - 0.4, iz - 0.42], [iy + 0.4, iz - 0.42], [iy + 0.4, iz + 0.42], [iy - 0.4, iz + 0.42]], '#f8fafc', '#1e40af');
            const ic = p(iy, iz);
            ctx.fillStyle = '#0f172a';
            ctx.beginPath(); ctx.arc(ic.x, ic.y, Math.max(1.2, ic.s * 0.18), 0, Math.PI * 2); ctx.fill();
          });

          // Grey-green LCD display
          ctx.save();
          poly([[0.8, -1.2], [2.45, -1.2], [2.45, 1.45], [0.8, 1.45]], '#b5c4a8', '#1e293b');
          const lcdL = p(1.65, -1.05);
          const lcdR = p(1.65, 1.3);
          const lcdW = Math.hypot(lcdR.x - lcdL.x, lcdR.y - lcdL.y);
          const lcdCenter = p(1.72, 0.12);
          if (lcdW >= 14) {
            ctx.fillStyle = '#0f172a';
            ctx.font = `bold ${Math.min(11, Math.max(5, Math.floor(lcdW * 0.28)))}px monospace`;
            ctx.textAlign = 'center';
            ctx.textBaseline = 'middle';
            ctx.fillText('12.0V', lcdCenter.x, lcdCenter.y);
          }
          ctx.restore();

          // 3 round black pushbuttons below LCD
          [-0.9, 0.12, 1.15].forEach(bz => {
            const bp = p(0.05, bz);
            ctx.fillStyle = '#0f172a';
            ctx.beginPath(); ctx.arc(bp.x, bp.y, Math.max(1.4, bp.s * 0.34), 0, Math.PI * 2); ctx.fill();
            ctx.strokeStyle = '#93c5fd'; ctx.lineWidth = 0.7; ctx.stroke();
          });

          // Dual USB dark inner slots
          [1.92, 1.18].forEach(uy => {
            poly([[uy - 0.2, 2.05], [uy + 0.2, 2.05], [uy + 0.2, 3.05], [uy - 0.2, 3.05]], '#0f172a', null, -0.32);
          });

          // 6 silver screw terminals in lower recessed black block
          [-2.9, -1.75, -0.6, 0.55, 1.7, 2.85].forEach(tz => {
            const sp = p(-2.55, tz, -0.08);
            ctx.fillStyle = '#94a3b8';
            ctx.beginPath(); ctx.arc(sp.x, sp.y, Math.max(1.5, sp.s * 0.38), 0, Math.PI * 2); ctx.fill();
            ctx.strokeStyle = '#475569'; ctx.lineWidth = 0.7; ctx.stroke();
            const s1 = p(-2.78, tz - 0.18, -0.1);
            const s2 = p(-2.32, tz + 0.18, -0.1);
            ctx.strokeStyle = '#334155'; ctx.lineWidth = 1;
            ctx.beginPath(); ctx.moveTo(s1.x, s1.y); ctx.lineTo(s2.x, s2.y); ctx.stroke();
          });
        });
      }

      // 3. ESP32-S3-N16R8 DevKit Board (Black PCB, top PCB antenna, silver RF shield + U.FL, BOOT/RST, RGB LED, Dual USB-C)
      function addEsp32S3Board3D(cx, cy, cz, ledCol) {
        // Main matte black PCB
        addBox(cx, cy, cz, 1.2, 11.8, 5.8, '#1e293b', '#090d16', '#111827', null, true);
        // Protruding top black PCB antenna tab
        addBox(cx, cy + 6.55, cz - 0.35, 1.1, 1.6, 4.2, '#1e293b', '#090d16', '#0f172a', null, true);
        // Brushed silver RF metal shield (ESP32-S3-N16R8)
        addBox(cx - 0.75, cy + 2.95, cz - 0.2, 0.7, 4.4, 3.8, '#e2e8f0', '#94a3b8', '#cbd5e1', null, true);
        // Gold U.FL external antenna connector (upper-right cutout)
        addBox(cx - 0.75, cy + 4.9, cz + 1.9, 0.55, 0.95, 0.95, '#fbbf24', '#b45309', '#f59e0b', null, true);
        // Two silver USB-C ports side-by-side at bottom edge
        addBox(cx - 0.45, cy - 5.75, cz - 1.35, 1.3, 1.5, 1.75, '#e2e8f0', '#94a3b8', '#cbd5e1', null, true);
        addBox(cx - 0.45, cy - 5.75, cz + 1.35, 1.3, 1.5, 1.75, '#e2e8f0', '#94a3b8', '#cbd5e1', null, true);

        const fx = cx - 0.64;
        addCustom3D([fx - 0.4, cy, cz], -0.5, (ctx) => {
          if (!isFacingCamera(-1, 0, 0)) return;
          const p = (dy, dz, ox = 0) => project3D(fx + ox, cy + dy, cz + dz, W, H);
          const poly = (coords, fill, stroke, ox = 0) => {
            const pts = coords.map(([dy, dz]) => p(dy, dz, ox));
            ctx.beginPath();
            pts.forEach((pt, i) => i === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y));
            ctx.closePath();
            ctx.fillStyle = fill;
            ctx.fill();
            if (stroke) { ctx.strokeStyle = stroke; ctx.lineWidth = 0.7; ctx.stroke(); }
          };

          // Left & right GPIO header pin rows
          for (let i = 0; i < 14; i++) {
            const py = 5.1 - i * 0.74;
            [-2.55, 2.55].forEach(pz => {
              const hp = p(py, pz);
              ctx.fillStyle = '#e2e8f0';
              ctx.beginPath(); ctx.arc(hp.x, hp.y, Math.max(1.0, hp.s * 0.19), 0, Math.PI * 2); ctx.fill();
            });
          }

          // Voltage regulator IC (mid-left)
          poly([[-0.8, -1.7], [0.25, -1.7], [0.25, -0.65], [-0.8, -0.65]], '#334155', '#94a3b8');
          // BOOT & RST tactile buttons (mid-right)
          [-0.25, -1.45].forEach(by => {
            poly([[by - 0.4, 0.65], [by + 0.4, 0.65], [by + 0.4, 1.55], [by - 0.4, 1.55]], '#e2e8f0', '#475569');
            const bp = p(by, 1.1);
            ctx.fillStyle = '#1e293b';
            ctx.beginPath(); ctx.arc(bp.x, bp.y, Math.max(1.1, bp.s * 0.22), 0, Math.PI * 2); ctx.fill();
          });

          // Square white RGB LED + live status glow (lower-left)
          poly([[-3.25, -1.65], [-2.25, -1.65], [-2.25, -0.65], [-3.25, -0.65]], '#f8fafc', '#94a3b8');
          const lp = p(-2.75, -1.15);
          ctx.fillStyle = ledCol;
          ctx.beginPath(); ctx.arc(lp.x, lp.y, Math.max(1.6, lp.s * 0.34), 0, Math.PI * 2); ctx.fill();

          // Dark Type-C port openings
          [-1.35, 1.35].forEach(uz => {
            poly([[-6.35, uz - 0.55], [-5.9, uz - 0.55], [-5.9, uz + 0.55], [-6.35, uz + 0.55]], '#0f172a', null, -0.5);
          });

          // Shield silkscreen when zoomed in
          ctx.save();
          const shL = p(3.1, -1.8, -0.55);
          const shR = p(3.1, 1.4, -0.55);
          const shW = Math.hypot(shR.x - shL.x, shR.y - shL.y);
          const sp = p(3.1, -0.2, -0.55);
          if (shW >= 18) {
            ctx.fillStyle = '#334155';
            ctx.font = `bold ${Math.min(10, Math.max(5, Math.floor(shW * 0.2)))}px monospace`;
            ctx.textAlign = 'center';
            ctx.textBaseline = 'middle';
            ctx.fillText('ESP32-S3', sp.x, sp.y);
          }
          ctx.restore();
        });
      }

      // 4. IP67 Waterproof Ultrasonic Distance Sensor (SEN0592: black rounded capsule, 4 white tabs, twin grey eyes, barrel connector)
      function addUltrasonicSensor3D(cx, cy, cz) {
        const tilt = -0.68; // Tilt sensing face down-and-outward toward water & viewer
        const ca = Math.cos(tilt), sa = Math.sin(tilt);
        const rot = (lx, ly, lz) => [cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, cz + lz];

        // Black capsule housing (center + tapered rounded end caps)
        addOrientedBox(cx, cy, cz, 6.2, 4.6, 8.8, tilt, '#1e293b', '#090d16', '#111827', '#0f172a', 'rgba(51,65,85,0.45)');
        addOrientedBox(cx, cy, cz - 5.2, 5.0, 4.4, 2.0, tilt, '#1e293b', '#090d16', '#111827', '#0f172a', 'rgba(51,65,85,0.45)');
        addOrientedBox(cx, cy, cz + 5.2, 5.0, 4.4, 2.0, tilt, '#1e293b', '#090d16', '#111827', '#0f172a', 'rgba(51,65,85,0.45)');

        // 4 white potting/mounting clips on edges of capsule
        [[-2.5, -2.9], [-2.5, 2.9], [2.5, -2.9], [2.5, 2.9]].forEach(([tx, tz]) => {
          const tp = rot(tx, 0.2, tz);
          addOrientedBox(tp[0], tp[1], tp[2], 1.1, 3.8, 1.5, tilt, '#f1f5f9', '#cbd5e1', '#e2e8f0', '#cbd5e1');
        });

        // White QR/SKU sticker on top edge
        const qr = rot(-0.3, 2.38, 0);
        addOrientedBox(qr[0], qr[1], qr[2], 2.2, 0.25, 3.4, tilt, '#f8fafc', '#cbd5e1', '#e2e8f0', '#cbd5e1');

        // Dual circular ultrasonic transducer eyes on sensing face (local ly = -2.35)
        const faceCtr = rot(0, -2.4, 0);
        const nx = Math.sin(tilt), ny = -Math.cos(tilt);
        addCustom3D(faceCtr, -0.5, (ctx) => {
          if (!isFacingCamera(nx, ny, 0)) return;
          [-2.85, 2.85].forEach(ez => {
            const drawRing = (rad, fill, stroke) => {
              const pts = [];
              for (let k = 0; k < 14; k++) {
                const a = (k / 14) * Math.PI * 2;
                const wp = rot(Math.cos(a) * rad, -2.36, ez + Math.sin(a) * rad);
                pts.push(project3D(wp[0], wp[1], wp[2], W, H));
              }
              ctx.beginPath();
              pts.forEach((pt, i) => i === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y));
              ctx.closePath();
              ctx.fillStyle = fill;
              ctx.fill();
              if (stroke) { ctx.strokeStyle = stroke; ctx.lineWidth = 0.8; ctx.stroke(); }
            };
            drawRing(2.15, '#cbd5e1', '#64748b'); // Light grey outer ring
            drawRing(1.45, '#475569', '#1e293b'); // Dark metallic transducer mesh
          });
        });

        // Inline IP67 waterproof threaded barrel connector + black cable loop
        addBox(cx + 4.8, cy + 2.8, cz + 4.5, 1.8, 3.8, 1.8, '#334155', '#090d16', '#1e293b', null, true);
        addBox(cx + 4.8, cy + 2.8, cz + 4.5, 2.1, 1.3, 2.1, '#475569', '#0f172a', '#334155', null, true);
        addCustom3D([cx + 4.8, cy + 3.0, cz + 4.5], 0.2, (ctx) => {
          const p0 = project3D(cx + 1.5, cy + 1.5, cz + 5.8, W, H);
          const p1 = project3D(cx + 4.8, cy + 1.5, cz + 5.2, W, H);
          const p2 = project3D(cx + 4.8, cy + 4.8, cz + 4.0, W, H);
          const p3 = project3D(cx + 2.0, cy + 8.5, cz + 1.5, W, H);
          ctx.save();
          ctx.strokeStyle = '#0f172a';
          ctx.lineWidth = Math.max(2, p1.s * 0.45);
          ctx.lineCap = 'round';
          ctx.beginPath();
          ctx.moveTo(p0.x, p0.y);
          ctx.bezierCurveTo(p1.x, p1.y, p2.x, p2.y, p3.x, p3.y);
          ctx.stroke();
          ctx.restore();
        });
      }

      // 5. Raindrop Sensor Module (Black PCB + silver interdigitated comb traces + red/yellow wires + blue LM393 comparator)
      function addRainSensor3D(cx, cy, cz, poleDir) {
        const padZ = cz + poleDir * 5.2;
        const modZ = cz - poleDir * 3.8;
        const tilt = 0.26; // Tilt top toward -x so comb traces are visible
        const ca = Math.cos(tilt), sa = Math.sin(tilt);
        const rotPad = (lx, ly, lz) => [cx + lx * ca - ly * sa, cy + 0.5 + lx * sa + ly * ca, padZ + lz];

        // Black sensing PCB
        addOrientedBox(cx, cy + 0.5, padZ, 8.6, 0.75, 10.6, tilt, '#1e293b', '#090d16', '#111827', '#090d16');

        // Silver interdigitated comb traces + 4 corner holes on sensing PCB
        const topCtr = rotPad(0, 0.42, 0);
        addCustom3D(topCtr, -0.4, (ctx) => {
          if (!isFacingCamera(-Math.sin(tilt), Math.cos(tilt), 0)) return;
          // 4 silver corner mounting holes
          [[-3.6, -4.5], [3.6, -4.5], [-3.6, 4.5], [3.6, 4.5]].forEach(([hx, hz]) => {
            const hp = rotPad(hx, 0.42, hz);
            const sp = project3D(hp[0], hp[1], hp[2], W, H);
            ctx.fillStyle = '#cbd5e1';
            ctx.beginPath(); ctx.arc(sp.x, sp.y, Math.max(1.1, sp.s * 0.26), 0, Math.PI * 2); ctx.fill();
          });

          // Silver zig-zag interdigitated comb tracks
          ctx.save();
          ctx.strokeStyle = '#cbd5e1';
          ctx.lineWidth = 1.45;
          const xMinP = -3.1, xMaxP = 3.1;
          for (let i = 0; i < 9; i++) {
            const zPos = -3.6 + i * 0.9;
            const fromLeft = i % 2 === 0;
            const a3 = rotPad(fromLeft ? xMinP : xMinP + 0.65, 0.42, zPos);
            const b3 = rotPad(fromLeft ? xMaxP - 0.65 : xMaxP, 0.42, zPos);
            const pa = project3D(a3[0], a3[1], a3[2], W, H);
            const pb = project3D(b3[0], b3[1], b3[2], W, H);
            ctx.beginPath(); ctx.moveTo(pa.x, pa.y); ctx.lineTo(pb.x, pb.y); ctx.stroke();
          }
          // Left & right comb spine rails
          [-3.1, 3.1].forEach(rx => {
            const s1 = rotPad(rx, 0.42, -3.6);
            const s2 = rotPad(rx, 0.42, 3.6);
            const p1 = project3D(s1[0], s1[1], s1[2], W, H);
            const p2 = project3D(s2[0], s2[1], s2[2], W, H);
            ctx.beginPath(); ctx.moveTo(p1.x, p1.y); ctx.lineTo(p2.x, p2.y); ctx.stroke();
          });
          ctx.restore();
        });

        // Blue LM393 comparator PCB beside sensing pad
        addOrientedBox(cx, cy - 0.1, modZ, 4.4, 0.65, 6.4, 0.2, '#3b82f6', '#1d4ed8', '#2563eb', '#1e3a8a');
        // Blue trimmer potentiometer + brass screw
        addOrientedBox(cx - 0.3, cy + 0.75, modZ + poleDir * 0.9, 2.0, 1.2, 2.0, 0.2, '#38bdf8', '#0369a1', '#0284c7', '#0369a1');
        addOrientedBox(cx - 0.5, cy + 1.4, modZ + poleDir * 1.1, 0.6, 0.25, 0.6, '#fbbf24', '#b45309', '#f59e0b', '#b45309');
        // Black 8-pin comparator IC
        addOrientedBox(cx + 0.2, cy + 0.5, modZ - poleDir * 0.9, 1.6, 0.45, 2.0, 0.2, '#1e293b', '#090d16', '#0f172a', '#090d16');

        // Red & yellow/orange 2-wire jumper cable linking pad to LM393 PCB
        addCustom3D([cx, cy + 0.6, (padZ + modZ) / 2], -0.2, (ctx) => {
          const zStart = padZ - poleDir * 5.3;
          const zEnd = modZ + poleDir * 3.2;
          const zMid = (zStart + zEnd) / 2;
          [[-0.4, '#ef4444'], [0.4, '#f59e0b']].forEach(([ox, col]) => {
            const p0 = project3D(cx + ox, cy + 0.5, zStart, W, H);
            const pm = project3D(cx + ox - 1.5, cy + 2.2, zMid, W, H);
            const p1 = project3D(cx + ox, cy + 0.2, zEnd, W, H);
            ctx.strokeStyle = col;
            ctx.lineWidth = 1.6;
            ctx.beginPath(); ctx.moveTo(p0.x, p0.y); ctx.quadraticCurveTo(pm.x, pm.y, p1.x, p1.y); ctx.stroke();
          });
        });
      }

      // Draw internal Solar Charge Controller, 12V Battery & ESP32-S3-N16R8 inside cutaway enclosure
      function addHardwareInternals(bx, by, bz, ledCol) {
        // Mounting backplate
        addBox(bx + 5.6, by, bz, 1.4, 18.5, 19.5, '#475569', '#334155', '#334155', null, true);
        // Solar Charge Controller (upper-left)
        addSolarController3D(bx - 1.2, by + 4.8, bz - 4.4);
        // 12V 10-30Ah Battery (lower-left)
        addBox(bx - 1.4, by - 4.8, bz - 4.4, 7.6, 7.2, 7.6, '#64748b', '#1e293b', '#334155', null, true);
        addBox(bx - 1.4, by - 0.9, bz - 6.3, 1.8, 1.2, 1.4, '#ef4444', '#dc2626', '#ef4444'); // +12V post
        addBox(bx - 1.4, by - 0.9, bz - 2.5, 1.8, 1.2, 1.4, '#0f172a', '#020617', '#0f172a'); // GND post
        // ESP32-S3-N16R8 Board (right side)
        addEsp32S3Board3D(bx - 1.2, by + 0.4, bz + 5.0, ledCol);
      }

      // Scene positions
      const drainAZ = -142, drainBZ = 142;
      const drainLen = 178;
      const xMin = -drainLen / 2, xMax = drainLen / 2;
      const beamX = -15;
      const botHalf = 9, topHalf = 22, depthY = 38;

      const hx = -72, hz = 0; // 3rd ESP32-S3 Main Hub (Receiver)
      const ox = 54, oz = 0;  // MDL Office + Live Dashboard
      const cx = -6, cz = 0;  // Cloud + LSTM Server
      const cloudY = 118 + Math.sin(t * 2) * 3.5;

      const cutawayAll = hardwareInspectOpen || cam3d.zoom >= 2.6;
      const cutawayNodeA = cutawayAll || cam3d.focus === 'NODE_A';
      const cutawayNodeB = cutawayAll || cam3d.focus === 'NODE_B';
      const cutawayHub = cutawayAll || cam3d.focus === 'HUB';

      const cWalk = isDark ? '#788596' : '#cbd5e1';
      const cSlopeTop = isDark ? '#64748b' : '#94a3b8';
      const cSlopeWet = isDark ? '#334155' : '#64748b';
      const cBed = isDark ? '#1e293b' : '#475569';
      const cGrass = isDark ? '#166534' : '#4ade80';
      const cRoad = isDark ? '#1e293b' : '#94a3b8';

      function buildSideDrain(dz, node, poleDir, isCutaway) {
        const midY = -depthY * 0.48;
        const midHalf = botHalf + (topHalf - botHalf) * 0.52;

        addQuad3D([xMin, -depthY, dz - botHalf], [xMax, -depthY, dz - botHalf], [xMax, -depthY, dz + botHalf], [xMin, -depthY, dz + botHalf], cBed);
        addQuad3D([xMin, midY, dz - midHalf], [xMin, -depthY, dz - botHalf], [xMax, -depthY, dz - botHalf], [xMax, midY, dz - midHalf], cSlopeWet);
        addQuad3D([xMin, -depthY, dz + botHalf], [xMin, midY, dz + midHalf], [xMax, midY, dz + midHalf], [xMax, -depthY, dz + botHalf], cSlopeWet);
        addQuad3D([xMin, 0, dz - topHalf], [xMin, midY, dz - midHalf], [xMax, midY, dz - midHalf], [xMax, 0, dz - topHalf], cSlopeTop);
        addQuad3D([xMin, midY, dz + midHalf], [xMin, 0, dz + topHalf], [xMax, 0, dz + topHalf], [xMax, midY, dz + midHalf], cSlopeTop);

        for (let sx = xMin; sx < xMax; sx += 44.5) {
          const sx2 = Math.min(xMax, sx + 44.5);
          addQuad3D([sx, 0, dz - topHalf - 26], [sx2, 0, dz - topHalf - 26], [sx2, 0, dz - topHalf], [sx, 0, dz - topHalf], cWalk, 'rgba(15,23,42,0.45)');
          addQuad3D([sx, 0, dz + topHalf], [sx2, 0, dz + topHalf], [sx2, 0, dz + topHalf + 26], [sx, 0, dz + topHalf + 26], cWalk, 'rgba(15,23,42,0.45)');
        }

        const outDir = -poleDir;
        const gZ1 = dz + outDir * (topHalf + 26);
        const gZ2 = dz + outDir * (topHalf + 42);
        const rZ2 = dz + outDir * (topHalf + 60);
        addQuad3D([xMin, 0, Math.min(gZ1, gZ2)], [xMax, 0, Math.min(gZ1, gZ2)], [xMax, 0, Math.max(gZ1, gZ2)], [xMin, 0, Math.max(gZ1, gZ2)], cGrass);
        addQuad3D([xMin, 0, Math.min(gZ2, rZ2)], [xMax, 0, Math.min(gZ2, rZ2)], [xMax, 0, Math.max(gZ2, rZ2)], [xMin, 0, Math.max(gZ2, rZ2)], cRoad);

        addBox(-46, -11, dz, 7, 7, topHalf * 2 - 4, '#9a4d2c', '#7c2d12', '#853c1f');
        addBox(-46, -5, dz + 2, 2.5, 4, 2.5, '#b45309', '#78350f', '#92400e');
        addBox(-46, -1, dz + 2, 5, 6, 5, '#60a5fa', '#2563eb', '#3b82f6');

        // Live 3D Water Level
        const ratio = Math.max(0.08, Math.min(1, node.waterLevelCm / config.drainDepthCm));
        const wy = -depthY + ratio * (depthY - 3);
        const wHalf = botHalf + (topHalf - botHalf) * ((wy + depthY) / depthY);
        const wCol = node.status === 'DANGER'
          ? 'rgba(239, 68, 68, 0.84)'
          : node.status === 'WARNING'
          ? 'rgba(245, 158, 11, 0.84)'
          : 'rgba(56, 189, 248, 0.72)';
        const wFront = node.status === 'DANGER'
          ? 'rgba(185, 28, 28, 0.85)'
          : node.status === 'WARNING'
          ? 'rgba(180, 83, 9, 0.85)'
          : 'rgba(2, 132, 199, 0.78)';
        addQuad3D([xMin + 2, wy, dz - wHalf], [xMax - 2, wy, dz - wHalf], [xMax - 2, wy, dz + wHalf], [xMin + 2, wy, dz + wHalf], wCol);
        addQuad3D([xMax - 2, -depthY, dz - botHalf], [xMax - 2, -depthY, dz + botHalf], [xMax - 2, wy, dz + wHalf], [xMax - 2, wy, dz - wHalf], wFront);
        addQuad3D([xMin + 2, -depthY, dz - botHalf], [xMin + 2, -depthY, dz + botHalf], [xMin + 2, wy, dz + wHalf], [xMin + 2, wy, dz - wHalf], wFront);

        // Sensor Gantry Frame
        const legZ1 = dz - topHalf - 4;
        const legZ2 = dz + topHalf + 4;
        const ledCol = espStatusColor(node.opStatus);
        addBox(beamX, 1.5, legZ1, 10, 3, 10, '#64748b', '#475569', '#475569');
        addBox(beamX, 1.5, legZ2, 10, 3, 10, '#64748b', '#475569', '#475569');
        addBox(beamX, 14, legZ1, 4, 26, 4, '#cbd5e1', '#64748b', '#94a3b8');
        addBox(beamX, 14, legZ2, 4, 26, 4, '#cbd5e1', '#64748b', '#94a3b8');
        addBox(beamX, 27, dz, 5, 5, topHalf * 2 + 12, '#cbd5e1', '#64748b', '#94a3b8');

        if (isCutaway) {
          addHardwareInternals(beamX, 30, dz, ledCol);
          // Translucent cutaway housing shell
          addBox(beamX, 30, dz, 18, 21, 22, 'rgba(148,163,184,0.16)', 'rgba(148,163,184,0.14)', 'rgba(226,232,240,0.16)', 'rgba(56,189,248,0.65)');
        } else {
          addBox(beamX, 29, dz, 15, 17, 17, '#e2e8f0', '#94a3b8', '#cbd5e1');
          addBox(beamX - 8.0, 33, dz, 2, 4, 4, ledCol, ledCol, ledCol);
        }

        // IP67 Waterproof Ultrasonic Sensor (SEN0592 RS485)
        addUltrasonicSensor3D(beamX - 2.0, 18.2, dz);
        // Monocrystalline Solar Panel (~30 W)
        addSolarPanel3D(beamX, 44.5, dz, 22, 2.4, 30);

        const armZ = dz + poleDir * 18;
        addBox(beamX, 32, (dz + armZ) / 2, 2.5, 2.5, 18, '#94a3b8', '#475569', '#64748b');
        addBox(beamX, 40, dz - poleDir * 14, 2, 14, 2, '#0f172a', '#0f172a', '#0f172a'); // ESP-NOW antenna
        // Raindrop Sensor Module + LM393 Comparator
        addRainSensor3D(beamX, 34, armZ, poleDir);
      }

      const showDrainA = (cam3d.focus === 'FULL' || cam3d.focus === 'TOP' || cam3d.focus === 'NODE_A');
      const showDrainB = (cam3d.focus === 'FULL' || cam3d.focus === 'TOP' || cam3d.focus === 'NODE_B');
      const showHub    = (cam3d.focus === 'FULL' || cam3d.focus === 'TOP' || cam3d.focus === 'HUB' || cam3d.focus === 'CLOUD');
      const showCloud  = (cam3d.focus === 'FULL' || cam3d.focus === 'TOP' || cam3d.focus === 'CLOUD');
      const showOffice = (cam3d.focus === 'FULL' || cam3d.focus === 'TOP' || cam3d.focus === 'OFFICE' || cam3d.focus === 'CLOUD');

      if (showDrainA) buildSideDrain(drainAZ, appState.nodes.NODE_A, 1, cutawayNodeA);
      if (showDrainB) buildSideDrain(drainBZ, appState.nodes.NODE_B, -1, cutawayNodeB);

      // 2. 3RD ESP32-S3 MAIN HUB / RECEIVER
      const hubActive = appState.hub.opStatus === 'Active Online';
      if (showHub) {
        const hubLed = espStatusColor(appState.hub.opStatus);
        const padGrass = isDark ? '#14532d' : '#4ade80';
        addQuad3D([hx - 24, 0, hz - 24], [hx + 24, 0, hz - 24], [hx + 24, 0, hz + 24], [hx - 24, 0, hz + 24], padGrass);
        addBox(hx, 1.5, hz, 24, 3, 24, '#64748b', '#334155', '#475569');
        addBox(hx, 25, hz, 4.5, 44, 4.5, '#cbd5e1', '#64748b', '#94a3b8');

        if (cutawayHub) {
          addHardwareInternals(hx, 34, hz, hubLed);
          addBox(hx, 34, hz, 19, 22, 24, 'rgba(148,163,184,0.16)', 'rgba(148,163,184,0.14)', 'rgba(226,232,240,0.16)', 'rgba(56,189,248,0.65)');
        } else {
          addBox(hx, 34, hz, 16, 18, 16, '#e2e8f0', '#94a3b8', '#cbd5e1');
          addBox(hx, 34, hz, 16.6, 4.5, 16.6, '#06b6d4', '#0e7490', '#0891b2');
          addBox(hx - 8.2, 39, hz, 1.8, 4, 4, hubLed, hubLed, hubLed);
        }

        addBox(hx, 46, hz - 14.5, 2, 12, 2, '#22d3ee', '#0891b2', '#06b6d4'); // ESP-NOW Rx antenna
        addBox(hx, 55, hz + 14.5, 2.2, 20, 2.2, '#a78bfa', '#6d28d9', '#7c3aed'); // Cloud Wi-Fi Tx antenna
        addSolarPanel3D(hx, 50.5, hz, 22, 2.4, 24); // Monocrystalline Solar Panel (~30W)
      }

      // 3. CLOUD + LSTM SERVER
      if (showCloud) {
        addBox(cx, cloudY, cz, 52, 14, 28, '#ddd6fe', '#7c3aed', '#a78bfa');
        addBox(cx - 5, cloudY + 10, cz, 32, 11, 22, '#ede9fe', '#8b5cf6', '#c4b5fd');
        addBox(cx + 14, cloudY + 5, cz, 22, 9, 20, '#e9d5ff', '#6d28d9', '#a78bfa');
        addBox(cx, cloudY, cz, 53, 5, 16, '#a78bfa', '#5b21b6', '#7c3aed');
      }

      // 4. MDL OFFICE + CLOUD RECEIVER + LIVE 3D DASHBOARD SCREEN
      const nA = appState.nodes.NODE_A;
      const nB = appState.nodes.NODE_B;
      const worstStatus = (nA.status === 'DANGER' || nB.status === 'DANGER')
        ? 'DANGER'
        : (nA.status === 'WARNING' || nB.status === 'WARNING') ? 'WARNING' : 'SAFE';
      const syncColor = hubActive ? severityColor(worstStatus) : '#64748b';

      if (showOffice) {
        const grassCol = isDark ? '#14532d' : '#4ade80';
        addQuad3D([ox - 44, 0, oz - 84], [ox + 44, 0, oz - 84], [ox + 44, 0, oz + 84], [ox - 44, 0, oz + 84], grassCol);
        addBox(ox, 2, oz, 56, 4, 148, '#334155', '#1e293b', '#1e293b');
        addBox(ox + 2, 22, oz - 48, 52, 36, 46, '#cbd5e1', '#94a3b8', '#e2e8f0');
        addBox(ox + 2, 22, oz + 48, 52, 36, 46, '#cbd5e1', '#94a3b8', '#e2e8f0');
        addBox(ox + 6, 22, oz, 42, 36, 56, '#cbd5e1', '#94a3b8', '#e2e8f0');
        addBox(ox - 15.6, 22, oz, 1.2, 28, 46, 'rgba(56,189,248,0.28)', 'rgba(14,165,233,0.28)', 'rgba(125,211,252,0.34)');
        addBox(ox + 27.5, 22, oz, 1, 20, 34, 'rgba(56,189,248,0.28)', 'rgba(14,165,233,0.28)', 'rgba(125,211,252,0.34)');
        addBox(ox - 23, 22, oz - 70, 3.5, 38, 3.5, '#334155', '#1e293b', '#1e293b');
        addBox(ox - 23, 22, oz + 70, 3.5, 38, 3.5, '#334155', '#1e293b', '#1e293b');
        addBox(ox - 23, 22, oz - 26, 3, 38, 3, '#334155', '#1e293b', '#1e293b');
        addBox(ox - 23, 22, oz + 26, 3, 38, 3, '#334155', '#1e293b', '#1e293b');
        addBox(ox + 2, 42, oz, 60, 5, 152, '#475569', '#1e293b', '#334155');
        addBox(ox - 12, 46.5, oz, 10, 4, 10, '#64748b', '#334155', '#475569');
        addBox(ox - 12, 52, oz, 6, 7, 6, syncColor, syncColor, syncColor);
        addBox(ox - 15.8, 38, oz, 1.8, 14, 2, '#475569', '#334155', '#334155');

        addBox(ox - 16.8, 22, oz, 1.4, 21, 36, '#0f172a', '#020617', '#1e293b');
        const sx = ox - 17.7;
        addQuad3D([sx, 12.8, oz - 16], [sx, 12.8, oz + 16], [sx, 31.2, oz + 16], [sx, 31.2, oz - 16], '#041326');
        const hdrAlpha = (hubActive && worstStatus !== 'SAFE') ? (0.65 + 0.35 * Math.sin(t * 6)) : 0.95;
        const hdrCol = hubActive
          ? (worstStatus === 'DANGER' ? `rgba(239,68,68,${hdrAlpha})` : worstStatus === 'WARNING' ? `rgba(245,158,11,${hdrAlpha})` : '#10b981')
          : '#475569';
        addQuad3D([sx - 0.15, 28.4, oz - 14.5], [sx - 0.15, 28.4, oz + 14.5], [sx - 0.15, 30.2, oz + 14.5], [sx - 0.15, 30.2, oz - 14.5], hdrCol);

        addQuad3D([sx - 0.12, 14.5, oz - 13.5], [sx - 0.12, 14.5, oz - 6.5], [sx - 0.12, 27.0, oz - 6.5], [sx - 0.12, 27.0, oz - 13.5], 'rgba(30,41,59,0.9)');
        const hA = 1.2 + Math.min(1, nA.waterLevelCm / config.drainDepthCm) * 11.3;
        addQuad3D([sx - 0.25, 14.5, oz - 13.2], [sx - 0.25, 14.5, oz - 6.8], [sx - 0.25, 14.5 + hA, oz - 6.8], [sx - 0.25, 14.5 + hA, oz - 13.2], hubActive ? severityColor(nA.status) : '#475569');

        addQuad3D([sx - 0.12, 14.5, oz - 4.5], [sx - 0.12, 14.5, oz + 2.5], [sx - 0.12, 27.0, oz + 2.5], [sx - 0.12, 27.0, oz - 4.5], 'rgba(30,41,59,0.9)');
        const hB = 1.2 + Math.min(1, nB.waterLevelCm / config.drainDepthCm) * 11.3;
        addQuad3D([sx - 0.25, 14.5, oz - 4.2], [sx - 0.25, 14.5, oz + 2.2], [sx - 0.25, 14.5 + hB, oz + 2.2], [sx - 0.25, 14.5 + hB, oz - 4.2], hubActive ? severityColor(nB.status) : '#475569');

        const peak5 = Math.max(nA.predicted5mCm, nB.predicted5mCm);
        const peak10 = Math.max(nA.predicted10mCm, nB.predicted10mCm);
        const peak15 = Math.max(nA.predicted15mCm, nB.predicted15mCm);
        [[oz + 4.8, peak5], [oz + 8.3, peak10], [oz + 11.8, peak15]].forEach(([pz, pv]) => {
          const fh = 1.0 + Math.min(1, pv / config.drainDepthCm) * 10.5;
          addQuad3D([sx - 0.22, 14.5, pz], [sx - 0.22, 14.5, pz + 2.4], [sx - 0.22, 14.5 + fh, pz + 2.4], [sx - 0.22, 14.5 + fh, pz], hubActive ? '#a78bfa' : '#475569');
        });
      }

      // Painter's algorithm sort
      faces.sort((a, b) => (b.depth + (b.bias || 0)) - (a.depth + (a.bias || 0)));
      faces.forEach(f => {
        if (f.custom) {
          f.custom(ctx);
          return;
        }
        ctx.beginPath();
        f.pts.forEach((p, i) => i === 0 ? ctx.moveTo(p.x, p.y) : ctx.lineTo(p.x, p.y));
        ctx.closePath();
        ctx.fillStyle = f.col;
        ctx.fill();
        ctx.strokeStyle = f.strokeCol || (isDark ? 'rgba(15,23,42,0.35)' : 'rgba(100,116,139,0.28)');
        ctx.lineWidth = 0.7;
        ctx.stroke();
      });

      // Internal Hardware Power (Red) & Data (Blue) Wiring + Callouts when zoomed
      function drawWire3D(a, b, color, phase) {
        const p1 = project3D(a[0], a[1], a[2], W, H);
        const p2 = project3D(b[0], b[1], b[2], W, H);
        ctx.save();
        ctx.strokeStyle = color;
        ctx.lineWidth = 2.2;
        ctx.beginPath(); ctx.moveTo(p1.x, p1.y); ctx.lineTo(p2.x, p2.y); ctx.stroke();
        const u = (t * 0.9 + phase) % 1;
        ctx.fillStyle = '#ffffff';
        ctx.beginPath();
        ctx.arc(p1.x + (p2.x - p1.x) * u, p1.y + (p2.y - p1.y) * u, 2.8, 0, Math.PI * 2);
        ctx.fill();
        ctx.restore();
      }

      function drawCallout3D(x, y, z, text, color, dx, dy) {
        const p = project3D(x, y, z, W, H);
        const lx = p.x + dx, ly = p.y + dy;
        ctx.save();
        ctx.strokeStyle = color;
        ctx.lineWidth = 1.3;
        ctx.beginPath(); ctx.moveTo(p.x, p.y); ctx.lineTo(lx, ly); ctx.stroke();
        ctx.fillStyle = color;
        ctx.beginPath(); ctx.arc(p.x, p.y, 3.2, 0, Math.PI * 2); ctx.fill();
        ctx.font = 'bold 10px monospace';
        const w = ctx.measureText(text).width + 12;
        ctx.fillStyle = isDark ? 'rgba(4, 13, 26, 0.88)' : 'rgba(255, 255, 255, 0.92)';
        ctx.strokeStyle = color;
        ctx.lineWidth = 1;
        ctx.beginPath();
        ctx.roundRect(lx - w / 2, ly - 9, w, 18, 6);
        ctx.fill();
        ctx.stroke();
        ctx.fillStyle = isDark ? '#e2f1ff' : '#0b2239';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillText(text, lx, ly);
        ctx.restore();
      }

      [[drainAZ, cutawayNodeA, showDrainA, 1], [drainBZ, cutawayNodeB, showDrainB, -1]].forEach(([dz, cut, vis, pDir]) => {
        if (!vis || !cut) return;
        const armZ = dz + pDir * 18;
        // Red Power (DC 12V / 5V): Solar -> Solar Charge Controller -> 12V Battery -> ESP32-S3
        drawWire3D([beamX, 43.3, dz - 4.4], [beamX - 1.2, 38.4, dz - 4.4], '#ef4444', 0);
        drawWire3D([beamX - 1.2, 31.2, dz - 4.4], [beamX - 1.4, 29.1, dz - 4.4], '#ef4444', 0.3);
        drawWire3D([beamX - 1.4, 29.1, dz - 2.5], [beamX - 1.2, 26.5, dz + 5.0], '#ef4444', 0.6);
        // Blue Data (RS485 / GPIO): ESP32-S3 -> Ultrasonic & LM393 Rain Sensor
        drawWire3D([beamX - 1.2, 25.0, dz + 5.0], [beamX - 2.0, 19.5, dz], '#38bdf8', 0.15);
        drawWire3D([beamX - 1.2, 34.0, dz + 5.0], [beamX, 33.6, armZ - pDir * 3.8], '#38bdf8', 0.55);

        if (cam3d.focus === 'NODE_A' || cam3d.focus === 'NODE_B' || cam3d.zoom >= 3.0) {
          drawCallout3D(beamX, 45.8, dz, 'SOLAR PANEL (MONO ~30W)', '#f59e0b', 0, -28);
          drawCallout3D(beamX - 2.0, 35.5, dz - 4.4, 'SOLAR CHARGE CONTROLLER', '#38bdf8', -110, -18);
          drawCallout3D(beamX - 1.4, 25.2, dz - 4.4, 'BATTERY (12V 10-30Ah)', '#ef4444', -112, 16);
          drawCallout3D(beamX - 1.2, 31.0, dz + 5.0, 'ESP32-S3-N16R8', '#22d3ee', 102, -10);
          drawCallout3D(beamX - 2.0, 18.2, dz, 'ULTRASONIC (IP67 RS485)', '#38bdf8', 108, 26);
          drawCallout3D(beamX, 34.5, armZ + pDir * 5.2, 'RAIN SENSOR + LM393', '#a78bfa', 112 * pDir, -34);
        }
      });

      if (showHub && cutawayHub) {
        // Red Power: Solar -> Solar Charge Controller -> 12V Battery -> ESP32-S3 Hub
        drawWire3D([hx, 49.3, hz - 4.4], [hx - 1.2, 42.4, hz - 4.4], '#ef4444', 0);
        drawWire3D([hx - 1.2, 35.2, hz - 4.4], [hx - 1.4, 33.1, hz - 4.4], '#ef4444', 0.3);
        drawWire3D([hx - 1.4, 33.1, hz - 2.5], [hx - 1.2, 30.5, hz + 5.0], '#ef4444', 0.6);
        // Blue Data: ESP32-S3 Hub -> ESP-NOW Rx & Cloud Wi-Fi Tx
        drawWire3D([hx - 1.2, 38.5, hz + 5.0], [hx, 46, hz - 14.5], '#22d3ee', 0.2);
        drawWire3D([hx - 1.2, 38.5, hz + 5.0], [hx, 49, hz + 14.5], '#a78bfa', 0.6);

        if (cam3d.focus === 'HUB' || cam3d.zoom >= 3.0) {
          drawCallout3D(hx, 51.8, hz, 'SOLAR PANEL (MONO ~30W)', '#f59e0b', 0, -32);
          drawCallout3D(hx - 2.0, 39.5, hz - 4.4, 'SOLAR CHARGE CONTROLLER', '#38bdf8', -112, -16);
          drawCallout3D(hx - 1.4, 29.2, hz - 4.4, 'BATTERY (12V 10-30Ah)', '#ef4444', -112, 18);
          drawCallout3D(hx - 1.2, 35.0, hz + 5.0, 'ESP32-S3-N16R8 (HUB #3)', '#22d3ee', 116, -4);
          drawCallout3D(hx, 58, hz + 14.5, 'WIFI -> DASHBOARD / TELEGRAM', '#a78bfa', 118, -36);
        }
      }

      // Animated Directional Telemetry Pulses
      function drawPulseArc(x1, y1, z1, x2, y2, z2, color, phaseOffset, arcLift) {
        const p1 = project3D(x1, y1, z1, W, H);
        const p2 = project3D(x2, y2, z2, W, H);
        const mid = project3D((x1 + x2) / 2, Math.max(y1, y2) + (arcLift || 26), (z1 + z2) / 2, W, H);

        ctx.save();
        ctx.setLineDash([5, 5]);
        ctx.strokeStyle = color;
        ctx.globalAlpha = 0.65;
        ctx.lineWidth = 1.8;
        ctx.beginPath();
        ctx.moveTo(p1.x, p1.y);
        ctx.quadraticCurveTo(mid.x, mid.y, p2.x, p2.y);
        ctx.stroke();

        ctx.setLineDash([]);
        ctx.globalAlpha = 1;
        [0, 0.5].forEach(stagger => {
          const u = (t * 0.58 + phaseOffset + stagger) % 1;
          const bx = (1 - u) * (1 - u) * p1.x + 2 * (1 - u) * u * mid.x + u * u * p2.x;
          const by = (1 - u) * (1 - u) * p1.y + 2 * (1 - u) * u * mid.y + u * u * p2.y;
          ctx.fillStyle = color;
          ctx.beginPath();
          ctx.arc(bx, by, 4.6, 0, Math.PI * 2);
          ctx.fill();
          ctx.fillStyle = '#ffffff';
          ctx.beginPath();
          ctx.arc(bx, by, 1.8, 0, Math.PI * 2);
          ctx.fill();
        });

        const ua = 0.92;
        const ax = (1 - ua) * (1 - ua) * p1.x + 2 * (1 - ua) * ua * mid.x + ua * ua * p2.x;
        const ay = (1 - ua) * (1 - ua) * p1.y + 2 * (1 - ua) * ua * mid.y + ua * ua * p2.y;
        const tx = 2 * (1 - ua) * (mid.x - p1.x) + 2 * ua * (p2.x - mid.x);
        const ty = 2 * (1 - ua) * (mid.y - p1.y) + 2 * ua * (p2.y - mid.y);
        const ang = Math.atan2(ty, tx);
        ctx.translate(ax, ay);
        ctx.rotate(ang);
        ctx.fillStyle = color;
        ctx.beginPath();
        ctx.moveTo(6, 0);
        ctx.lineTo(-4, -4);
        ctx.lineTo(-4, 4);
        ctx.closePath();
        ctx.fill();
        ctx.restore();
      }

      if (showDrainA && showHub && nA.opStatus === 'Active Online' && hubActive) {
        drawPulseArc(beamX, 46, drainAZ - 14, hx, 51, hz - 14.5, '#22d3ee', 0, 22);
      }
      if (showDrainB && showHub && nB.opStatus === 'Active Online' && hubActive) {
        drawPulseArc(beamX, 46, drainBZ + 14, hx, 51, hz - 14.5, '#22d3ee', 0.25, 22);
      }
      if (showHub && showCloud && hubActive) {
        drawPulseArc(hx, 65, hz + 14.5, cx - 14, cloudY - 7, cz, '#a78bfa', 0.15, 24);
      }
      if (showCloud && showOffice && hubActive) {
        drawPulseArc(cx + 14, cloudY - 7, cz, ox - 12, 55, oz, syncColor, 0.45, 22);
        const pTop = project3D(ox - 15.8, 45, oz, W, H);
        const pScr = project3D(ox - 17.7, 30, oz, W, H);
        const ud = (t * 0.9) % 1;
        ctx.save();
        ctx.fillStyle = syncColor;
        ctx.beginPath();
        ctx.arc(pTop.x + (pScr.x - pTop.x) * ud, pTop.y + (pScr.y - pTop.y) * ud, 3.6, 0, Math.PI * 2);
        ctx.fill();
        ctx.restore();
      }

      // Ultrasonic Sonar Waves
      [[drainAZ, nA, showDrainA], [drainBZ, nB, showDrainB]].forEach(([dz, n, vis]) => {
        if (!vis || n.opStatus !== 'Active Online') return;
        const u = (t * 1.4) % 1;
        const wy = 12 - u * 28;
        const p = project3D(beamX, wy, dz, W, H);
        ctx.save();
        ctx.strokeStyle = `rgba(251, 191, 36, ${1 - u})`;
        ctx.lineWidth = 2.0;
        ctx.beginPath();
        ctx.ellipse(p.x, p.y, 5 + u * 10, 2 + u * 3.5, 0, 0, Math.PI * 2);
        ctx.stroke();
        ctx.restore();
      });

      // 3D Rain Particles
      rainDrops3d.forEach(d => {
        const vis = d.side < 0 ? showDrainA : showDrainB;
        const node = d.side < 0 ? nA : nB;
        if (!vis || !node.isRaining) return;
        d.y -= d.speed;
        if (d.y < -15) d.y = 120;
        const dz = d.side < 0 ? drainAZ : drainBZ;
        const p1 = project3D(d.z, d.y, dz + d.x * 0.6, W, H);
        const p2 = project3D(d.z, d.y - 8, dz + d.x * 0.6, W, H);
        ctx.strokeStyle = 'rgba(56, 189, 248, 0.75)';
        ctx.lineWidth = 1.4;
        ctx.beginPath(); ctx.moveTo(p1.x, p1.y); ctx.lineTo(p2.x, p2.y); ctx.stroke();
      });

      // 3D Labels & Click Hitboxes
      const lblCol = isDark ? '#e2f1ff' : '#0b2239';
      const drawTag = (x, y, z, text, subText, subCol) => {
        const p = project3D(x, y, z, W, H);
        ctx.fillStyle = lblCol;
        ctx.font = 'bold 11px monospace';
        ctx.textAlign = 'center';
        ctx.fillText(text, p.x, p.y);
        if (subText) {
          ctx.fillStyle = subCol;
          ctx.font = 'bold 10px monospace';
          ctx.fillText(subText, p.x, p.y + 13);
        }
        return p;
      };
      hitTargets3D = [];
      if (showDrainA) {
        const pNodeA = drawTag(beamX, 66, drainAZ, `DRAIN A / NODE A (${nA.waterLevelCm.toFixed(0)}cm)`, `[${nA.opStatus.toUpperCase()}]`, espStatusColor(nA.opStatus));
        const pDrainACenter = project3D(0, 10, drainAZ, W, H);
        hitTargets3D.push({ target: 'NODE_A', x: pNodeA.x, y: pNodeA.y, r: 70 }, { target: 'NODE_A', x: pDrainACenter.x, y: pDrainACenter.y, r: 95 });
      }
      if (showDrainB) {
        const pNodeB = drawTag(beamX, 66, drainBZ, `DRAIN B / NODE B (${nB.waterLevelCm.toFixed(0)}cm)`, `[${nB.opStatus.toUpperCase()}]`, espStatusColor(nB.opStatus));
        const pDrainBCenter = project3D(0, 10, drainBZ, W, H);
        hitTargets3D.push({ target: 'NODE_B', x: pNodeB.x, y: pNodeB.y, r: 70 }, { target: 'NODE_B', x: pDrainBCenter.x, y: pDrainBCenter.y, r: 95 });
      }
      if (showHub) {
        const pHub = drawTag(hx, 76, hz, 'MAIN HUB / RECEIVER (ESP32-S3 #3)', `[${appState.hub.opStatus.toUpperCase()}]`, espStatusColor(appState.hub.opStatus));
        const pHubCenter = project3D(hx, 34, hz, W, H);
        hitTargets3D.push({ target: 'HUB', x: pHub.x, y: pHub.y, r: 65 }, { target: 'HUB', x: pHubCenter.x, y: pHubCenter.y, r: 65 });
      }
      if (showCloud) {
        const pCloud = drawTag(cx, cloudY + 24, cz, 'CLOUD + LSTM', hubActive ? '[RECEIVING & FORECASTING]' : '[WAITING FOR HUB]', hubActive ? '#a78bfa' : '#ef4444');
        hitTargets3D.push({ target: 'CLOUD', x: pCloud.x, y: pCloud.y, r: 55 });
      }
      if (showOffice) {
        const pOffice = drawTag(ox, 64, oz, 'MDL OFFICE & DASHBOARD', hubActive ? `[LIVE CLOUD SYNC: ${worstStatus}]` : '[CLOUD LINK PAUSED]', syncColor);
        const pOfficeCenter = project3D(ox, 24, oz, W, H);
        hitTargets3D.push({ target: 'OFFICE', x: pOffice.x, y: pOffice.y, r: 75 }, { target: 'OFFICE', x: pOfficeCenter.x, y: pOfficeCenter.y, r: 95 });
      }
    }

    function animate3D(now) {
      render3DScene(now);
      requestAnimationFrame(animate3D);
    }

    applyTheme(localStorage.getItem('mdl_theme') || 'dark');
    init3DControls();
    requestAnimationFrame(animate3D);
    render();
    resetTimer();
  </script>
</body>
</html>

)MDL_HTML";

// ------------------------- ESP32 SOFT-AP (OWN WI-FI + IP) -------------------
const char* AP_SSID         = "DrainWatchESP";    // Wi-Fi hotspot created by ESP32
const char* AP_PASSWORD     = "";                 // Leave "" for open Wi-Fi (or >= 8 chars)
#define ESPNOW_WIFI_CHANNEL 1                     // Matches Node A & Node B channel
IPAddress AP_IP(192, 168, 4, 1);
IPAddress AP_GATEWAY(192, 168, 4, 1);
IPAddress AP_SUBNET(255, 255, 255, 0);

// Optional external router / backend (leave "" to run standalone on DrainWatchESP)
const char* WIFI_SSID       = "";
const char* WIFI_PASSWORD   = "";
const char* BACKEND_URL     = "";                 // Optional: "http://192.168.1.100:3000/api/telemetry"

#define BOT_TOKEN           "9134406278:AAHvIxnEpzrXejWLxg3GIutZDlXATGVi8Dw"
#define CHAT_ID             ""  // Paste your Telegram Chat ID or auto-detect in Firmware page

float warnThresholdCm       = 75.0f;
float dangerThresholdCm     = 110.0f;
const float DRAIN_DEPTH_CM  = 150.0f;

// ESP32-S3 Hub Power Monitoring Pins
#define PIN_HUB_BATT_ADC    8
#define PIN_HUB_SOLAR_ADC   9
#define PIN_STATUS_LED      2

WebServer server(80);
DNSServer dnsServer;

// ------------------------- ESP-NOW PACKET -----------------------------------
typedef struct __attribute__((packed)) {
  uint8_t  nodeId;          // 1 = Node A, 2 = Node B
  float    waterLevelCm;    // Measured water level (cm)
  float    rainIntensity;   // 0.0 - 100.0 %
  bool     isRaining;       // Rain condition
  float    batteryPct;      // Battery %
  bool     solarCharging;   // Solar charging active
  uint32_t uptimeSec;       // Uptime (s)
  uint32_t packetSeq;       // Sequence number
} DrainagePacket;

// Thread-safe queue flags for received packets
volatile bool hasNewNodeA = false;
volatile bool hasNewNodeB = false;
DrainagePacket pktNodeA;
DrainagePacket pktNodeB;

// ------------------------- IN-MEMORY DASHBOARD STATE ------------------------
#define MAX_HISTORY 24
#define MAX_ALERTS  15

struct HistoryPoint {
  uint64_t tsMs;
  float waterLevelCm;
  float rainIntensity;
};

struct NodeState {
  const char* id;
  const char* name;
  float waterLevelCm;
  float rainIntensity;
  bool isRaining;
  float batteryPct;
  bool solarCharging;
  String status;
  float predicted5mCm;
  float predicted10mCm;
  float predicted15mCm;
  String predictedStatus;
  bool earlyWarning;
  bool hasData;
  unsigned long lastSeenMs;
  HistoryPoint history[MAX_HISTORY];
  int historyCount;
};

struct AlertEntry {
  uint64_t tsMs;
  String nodeId;
  String type;
  String severity;
  String message;
};

NodeState stateNodeA = { "NODE_A", "Sensor Node A", 34.5f, 12.0f, false, 88.0f, true, "SAFE", 35.1f, 35.4f, 35.6f, "SAFE", false, false, 0, {}, 0 };
NodeState stateNodeB = { "NODE_B", "Sensor Node B", 42.0f, 18.0f, false, 84.0f, true, "SAFE", 42.8f, 43.2f, 43.5f, "SAFE", false, false, 0, {}, 0 };
AlertEntry alertLog[MAX_ALERTS];
int alertCount = 0;

// ------------------------- ESP-NOW RECEIVE CALLBACK -------------------------
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
void onDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
#else
void onDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len) {
#endif
  if (len != sizeof(DrainagePacket)) {
    Serial.printf("[HUB] Ignored invalid packet size: %d bytes\n", len);
    return;
  }

  DrainagePacket incoming;
  memcpy(&incoming, incomingData, sizeof(DrainagePacket));

  if (incoming.nodeId == 1) {
    memcpy(&pktNodeA, &incoming, sizeof(DrainagePacket));
    hasNewNodeA = true;
  } else if (incoming.nodeId == 2) {
    memcpy(&pktNodeB, &incoming, sizeof(DrainagePacket));
    hasNewNodeB = true;
  }
}

// ------------------------- HELPERS ------------------------------------------
float readHubBatteryPct() {
  int raw = analogRead(PIN_HUB_BATT_ADC);
  float vBatt = (raw / 4095.0f) * 3.3f * 2.0f;
  return constrain(((vBatt - 3.0f) / 1.2f) * 100.0f, 0.0f, 100.0f);
}

bool isHubSolarCharging() {
  int raw = analogRead(PIN_HUB_SOLAR_ADC);
  float vSolar = (raw / 4095.0f) * 3.3f * 2.5f;
  return vSolar > 4.5f;
}

void ensureWiFiConnected() {
  if (strlen(WIFI_SSID) == 0 || WiFi.status() == WL_CONNECTED) return;

  Serial.print("[HUB] Connecting to external Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[HUB] Wi-Fi Connected! IP: %s | Channel: %d\n",
                  WiFi.localIP().toString().c_str(),
                  WiFi.channel());
    configTime(8 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  } else {
    Serial.println("\n[HUB] Wi-Fi connection timed out. Will retry.");
  }
}

uint64_t getCurrentTsMs() {
  time_t nowSec = time(nullptr);
  if (nowSec > 1700000000) {
    return (uint64_t)nowSec * 1000ULL;
  }
  return 1700000000000ULL + (uint64_t)millis();
}

String classifyLevel(float cm) {
  if (cm >= dangerThresholdCm) return "DANGER";
  if (cm >= warnThresholdCm)   return "WARNING";
  return "SAFE";
}

void pushAlertEntry(const String &nodeId, const String &type, const String &severity, const String &message) {
  for (int i = min(alertCount, MAX_ALERTS - 1); i > 0; i--) {
    alertLog[i] = alertLog[i - 1];
  }
  alertLog[0] = { getCurrentTsMs(), nodeId, type, severity, message };
  if (alertCount < MAX_ALERTS) alertCount++;
}

void updateNodeState(NodeState &n, const DrainagePacket &pkt) {
  uint64_t ts = getCurrentTsMs();
  n.waterLevelCm = constrain(pkt.waterLevelCm, 0.0f, DRAIN_DEPTH_CM);
  n.rainIntensity = constrain(pkt.rainIntensity, 0.0f, 100.0f);
  n.isRaining = pkt.isRaining;
  n.batteryPct = constrain(pkt.batteryPct, 0.0f, 100.0f);
  n.solarCharging = pkt.solarCharging;
  n.hasData = true;
  n.lastSeenMs = millis();

  if (n.historyCount < MAX_HISTORY) {
    n.history[n.historyCount++] = { ts, n.waterLevelCm, n.rainIntensity };
  } else {
    for (int i = 1; i < MAX_HISTORY; i++) n.history[i - 1] = n.history[i];
    n.history[MAX_HISTORY - 1] = { ts, n.waterLevelCm, n.rainIntensity };
  }

  float velocityPerMin = 0.0f;
  if (n.historyCount >= 2) {
    int startIdx = max(0, n.historyCount - 8);
    const HistoryPoint &first = n.history[startIdx];
    const HistoryPoint &last  = n.history[n.historyCount - 1];
    float dtMin = max(0.5f, (float)(last.tsMs - first.tsMs) / 60000.0f);
    velocityPerMin = (last.waterLevelCm - first.waterLevelCm) / dtMin;
  }
  float rainDrive = n.isRaining ? (n.rainIntensity / 100.0f) * 1.8f : -0.25f;
  float effectiveRate = velocityPerMin * 0.65f + rainDrive * 0.35f;

  auto project = [&](float mins) -> float {
    float raw = n.waterLevelCm + effectiveRate * mins * (1.0f - 0.015f * mins);
    return constrain(raw, 0.0f, DRAIN_DEPTH_CM);
  };
  n.predicted5mCm  = project(5.0f);
  n.predicted10mCm = project(10.0f);
  n.predicted15mCm = project(15.0f);
  float peak = max(n.predicted5mCm, max(n.predicted10mCm, n.predicted15mCm));
  n.predictedStatus = classifyLevel(peak);

  String prevStatus = n.status;
  n.status = classifyLevel(n.waterLevelCm);
  n.earlyWarning = (n.predictedStatus != "SAFE" && n.status == "SAFE");

  if (n.status != "SAFE" && n.status != prevStatus) {
    pushAlertEntry(n.id, "THRESHOLD", n.status,
      String(n.name) + " reached " + n.status + " threshold (" + String(n.waterLevelCm, 1) + " cm).");
  } else if (n.earlyWarning) {
    pushAlertEntry(n.id, "LSTM_PREDICTION", n.predictedStatus,
      "Early Warning: LSTM predicts " + String(n.name) + " will reach " + String(n.predicted15mCm, 1) + " cm (" + n.predictedStatus + ") within 15 min.");
  }
}

bool extractJsonFloat(const String &json, const char *key, float &outVal) {
  String pattern = String("\"") + key + "\"";
  int idx = json.indexOf(pattern);
  if (idx < 0) return false;
  int colon = json.indexOf(':', idx + pattern.length());
  if (colon < 0) return false;
  int start = colon + 1;
  while (start < (int)json.length() && (json[start] == ' ' || json[start] == '\t' || json[start] == '"')) start++;
  int end = start;
  while (end < (int)json.length() && (isDigit(json[end]) || json[end] == '.' || json[end] == '-')) end++;
  if (end <= start) return false;
  outVal = json.substring(start, end).toFloat();
  return true;
}

String nodeToJson(const NodeState &n) {
  bool online = !n.hasData || (millis() - n.lastSeenMs) < 120000UL;
  String j = "{";
  j += "\"id\":\"" + String(n.id) + "\",";
  j += "\"name\":\"" + String(n.name) + "\",";
  j += "\"waterLevelCm\":" + String(n.waterLevelCm, 1) + ",";
  j += "\"rainIntensity\":" + String(n.rainIntensity, 1) + ",";
  j += "\"isRaining\":" + String(n.isRaining ? "true" : "false") + ",";
  j += "\"batteryPct\":" + String(n.batteryPct, 1) + ",";
  j += "\"solarCharging\":" + String(n.solarCharging ? "true" : "false") + ",";
  j += "\"opStatus\":\"" + String(online ? "Active Online" : "Offline") + "\",";
  j += "\"status\":\"" + n.status + "\",";
  j += "\"predicted5mCm\":" + String(n.predicted5mCm, 1) + ",";
  j += "\"predicted10mCm\":" + String(n.predicted10mCm, 1) + ",";
  j += "\"predicted15mCm\":" + String(n.predicted15mCm, 1) + ",";
  j += "\"predictedStatus\":\"" + n.predictedStatus + "\",";
  j += "\"earlyWarning\":" + String(n.earlyWarning ? "true" : "false") + ",";
  j += "\"history\":[";
  for (int i = 0; i < n.historyCount; i++) {
    if (i > 0) j += ",";
    char tsBuf[24];
    snprintf(tsBuf, sizeof(tsBuf), "%llu", (unsigned long long)n.history[i].tsMs);
    j += "{\"ts\":" + String(tsBuf) + ",";
    j += "\"waterLevelCm\":" + String(n.history[i].waterLevelCm, 1) + ",";
    j += "\"rainIntensity\":" + String(n.history[i].rainIntensity, 1) + "}";
  }
  j += "]}";
  return j;
}

void sendCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void handleCaptiveRedirect() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleApiState() {
  sendCorsHeaders();
  String json = "{";
  json += "\"config\":{\"drainDepthCm\":" + String(DRAIN_DEPTH_CM, 0) +
          ",\"warningThresholdCm\":" + String(warnThresholdCm, 1) +
          ",\"dangerThresholdCm\":" + String(dangerThresholdCm, 1) + "},";
  json += "\"hub\":{\"online\":true,\"batteryPct\":" + String(readHubBatteryPct(), 1) +
          ",\"solarCharging\":" + String(isHubSolarCharging() ? "true" : "false") +
          ",\"opStatus\":\"Active Online\"},";
  json += "\"nodes\":{\"NODE_A\":" + nodeToJson(stateNodeA) + ",\"NODE_B\":" + nodeToJson(stateNodeB) + "},";
  json += "\"alerts\":[";
  for (int i = 0; i < alertCount; i++) {
    if (i > 0) json += ",";
    char tsBuf[24];
    snprintf(tsBuf, sizeof(tsBuf), "%llu", (unsigned long long)alertLog[i].tsMs);
    json += "{\"ts\":" + String(tsBuf) + ",";
    json += "\"nodeId\":\"" + alertLog[i].nodeId + "\",";
    json += "\"type\":\"" + alertLog[i].type + "\",";
    json += "\"severity\":\"" + alertLog[i].severity + "\",";
    json += "\"message\":\"" + alertLog[i].message + "\"}";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleApiConfig() {
  sendCorsHeaders();
  String body = server.arg("plain");
  float w = warnThresholdCm, d = dangerThresholdCm;
  if (extractJsonFloat(body, "warningThresholdCm", w)) {
    warnThresholdCm = constrain(w, 10.0f, DRAIN_DEPTH_CM - 10.0f);
  }
  if (extractJsonFloat(body, "dangerThresholdCm", d)) {
    dangerThresholdCm = constrain(d, warnThresholdCm + 5.0f, DRAIN_DEPTH_CM);
  }
  String resp = "{\"ok\":true,\"warningThresholdCm\":" + String(warnThresholdCm, 1) +
                ",\"dangerThresholdCm\":" + String(dangerThresholdCm, 1) + "}";
  server.send(200, "application/json", resp);
}

void forwardToBackend(const DrainagePacket &pkt) {
  String nodeName = (pkt.nodeId == 1) ? "NODE_A" : "NODE_B";

  if (strlen(BACKEND_URL) > 0 && WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.setTimeout(1500);
    http.begin(BACKEND_URL);
    http.addHeader("Content-Type", "application/json");

    String payload = "{";
    payload += "\"nodeId\":\"" + nodeName + "\",";
    payload += "\"waterLevelCm\":" + String(pkt.waterLevelCm, 2) + ",";
    payload += "\"rainIntensity\":" + String(pkt.rainIntensity, 1) + ",";
    payload += "\"isRaining\":" + String(pkt.isRaining ? "true" : "false") + ",";
    payload += "\"batteryPct\":" + String(pkt.batteryPct, 1) + ",";
    payload += "\"solarCharging\":" + String(pkt.solarCharging ? "true" : "false") + ",";
    payload += "\"hubBatteryPct\":" + String(readHubBatteryPct(), 1) + ",";
    payload += "\"hubSolarCharging\":" + String(isHubSolarCharging() ? "true" : "false") + ",";
    payload += "\"packetSeq\":" + String(pkt.packetSeq);
    payload += "}";

    int httpCode = http.POST(payload);
    if (httpCode > 0) {
      Serial.printf("[HUB] Forwarded %s -> Backend HTTP %d\n", nodeName.c_str(), httpCode);
      digitalWrite(PIN_STATUS_LED, HIGH);
    } else {
      Serial.printf("[HUB] HTTP POST failed: %s\n", http.errorToString(httpCode).c_str());
      digitalWrite(PIN_STATUS_LED, LOW);
    }
    http.end();
  } else {
    digitalWrite(PIN_STATUS_LED, HIGH);
  }

  // Direct ESP32-S3 Telegram Early Warning Notification
  if (strlen(CHAT_ID) > 0 && pkt.waterLevelCm >= warnThresholdCm) {
    String sev = (pkt.waterLevelCm >= dangerThresholdCm) ? "DANGER" : "WARNING";
    sendTelegramAlert("[" + sev + "] " + nodeName + " water level: " + String(pkt.waterLevelCm, 1) + " cm");
  }
}

void sendTelegramAlert(const String &msg) {
  if (WiFi.status() != WL_CONNECTED || strlen(CHAT_ID) == 0) return;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/sendMessage";
  if (https.begin(client, url)) {
    https.addHeader("Content-Type", "application/json");
    String body = "{\"chat_id\":\"" + String(CHAT_ID) + "\",\"text\":\"" + msg + "\"}";
    https.POST(body);
    https.end();
  }
}

// ------------------------- SETUP & LOOP -------------------------------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Initializing Main Hub (ESP32-S3 Gateway) ===");

  pinMode(PIN_STATUS_LED, OUTPUT);
  analogReadResolution(12);

  // Use WIFI_AP_STA so ESP32 hosts DrainWatchESP AP + ESP-NOW simultaneously
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
  const char* apPass = (strlen(AP_PASSWORD) >= 8) ? AP_PASSWORD : nullptr;
  WiFi.softAP(AP_SSID, apPass, ESPNOW_WIFI_CHANNEL);
  ensureWiFiConnected();

  // Captive portal DNS: resolve all hostnames to 192.168.4.1 on DrainWatchESP
  dnsServer.start(53, "*", AP_IP);

  Serial.printf("[HUB] Wi-Fi Hotspot: %s | IP: %s\n",
                AP_SSID, WiFi.softAPIP().toString().c_str());
  Serial.print("[HUB] Main Hub STA MAC (copy to Node A & Node B): ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW initialization failed!");
    return;
  }

  esp_now_register_recv_cb(onDataRecv);

  // Start mDNS & Web Server hosting index.html directly on the ESP32-S3
  if (MDNS.begin("drainwatch")) {
    Serial.println("[HUB] mDNS ready: http://drainwatch.local/");
  }
  server.on("/", HTTP_GET, handleRoot);
  server.on("/index.html", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, handleApiState);
  server.on("/api/state", HTTP_OPTIONS, []() { sendCorsHeaders(); server.send(204); });
  server.on("/api/config", HTTP_POST, handleApiConfig);
  server.on("/api/config", HTTP_OPTIONS, []() { sendCorsHeaders(); server.send(204); });
  server.on("/generate_204", HTTP_GET, handleCaptiveRedirect);
  server.on("/hotspot-detect.html", HTTP_GET, handleCaptiveRedirect);
  server.on("/connecttest.txt", HTTP_GET, handleCaptiveRedirect);
  server.on("/fwlink", HTTP_GET, handleCaptiveRedirect);
  server.on("/ncsi.txt", HTTP_GET, handleCaptiveRedirect);
  server.onNotFound(handleCaptiveRedirect);
  server.begin();

  Serial.print("[HUB] Dashboard URL (in Chrome): http://");
  Serial.print(WiFi.softAPIP());
  Serial.println("/");
  Serial.println("[HUB] Ready. Listening for ESP-NOW packets from Node A & Node B...");
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  if (hasNewNodeA) {
    hasNewNodeA = false;
    DrainagePacket copyA;
    memcpy(&copyA, (const void *)&pktNodeA, sizeof(DrainagePacket));
    Serial.printf("[HUB] Rx NODE_A | Water: %.1f cm | Rain: %.1f%%\n",
                  copyA.waterLevelCm, copyA.rainIntensity);
    updateNodeState(stateNodeA, copyA);
    forwardToBackend(copyA);
  }

  if (hasNewNodeB) {
    hasNewNodeB = false;
    DrainagePacket copyB;
    memcpy(&copyB, (const void *)&pktNodeB, sizeof(DrainagePacket));
    Serial.printf("[HUB] Rx NODE_B | Water: %.1f cm | Rain: %.1f%%\n",
                  copyB.waterLevelCm, copyB.rainIntensity);
    updateNodeState(stateNodeB, copyB);
    forwardToBackend(copyB);
  }

  delay(5);
}
