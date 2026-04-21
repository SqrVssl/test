// api/alert.js  –  Vercel Serverless Function
// Deploy this to Vercel. The ESP32 will POST JSON to:
//   https://<your-vercel-app>.vercel.app/api/alert
//
// Required Environment Variables (set in Vercel dashboard → Settings → Environment Variables):
//   SMTP_HOST     e.g. smtp.gmail.com
//   SMTP_PORT     e.g. 465
//   SMTP_USER     your Gmail address (or other SMTP user)
//   SMTP_PASS     your Gmail App Password (NOT your account password)
//   ALERT_TO      recipient email address
//   ALERT_SECRET  a shared secret string; must match ALERT_SECRET in your .ino

const nodemailer = require("nodemailer");

export default async function handler(req, res) {
  // Only accept POST
  if (req.method !== "POST") {
    return res.status(405).json({ error: "Method not allowed" });
  }

  // ---------- Auth check ----------
  const secret = req.headers["x-alert-secret"];
  if (!secret || secret !== process.env.ALERT_SECRET) {
    return res.status(401).json({ error: "Unauthorized" });
  }

  // ---------- Parse body ----------
  const {
    type,      // "emergency" | "temp" | "leads_off"
    temp,
    hum,
    ecg,
    flex1,
    flex2,
    uptime,
    ip,
  } = req.body;

  if (!type) {
    return res.status(400).json({ error: "Missing alert type" });
  }

  // ---------- Build email content ----------
  const subjects = {
    emergency:  "🚨 EMERGENCY – Paramov Patient Monitor",
    temp:       "⚠️  High Temperature Alert – Paramov",
    leads_off:  "⚠️  ECG Leads Off – Paramov",
  };

  const subject = subjects[type] || "⚠️ Paramov Alert";

  const html = `
<div style="font-family:Arial,sans-serif;max-width:560px;margin:0 auto;background:#070d1a;color:#e8f0fe;border-radius:12px;overflow:hidden;">
  <div style="background:${type === "emergency" ? "#f04438" : "#f79009"};padding:18px 24px;">
    <h2 style="margin:0;color:#fff;font-size:20px;">
      ${type === "emergency" ? "🚨 EMERGENCY DETECTED" : type === "temp" ? "⚠️ HIGH TEMPERATURE" : "⚠️ ECG LEADS OFF"}
    </h2>
  </div>
  <div style="padding:24px;">
    <p style="margin:0 0 16px;color:#a0b0cc;font-size:14px;">
      Alert triggered by <strong style="color:#2e90fa;">Paramov Patient Monitor</strong>
    </p>
    <table style="width:100%;border-collapse:collapse;font-size:14px;">
      <tr style="border-bottom:1px solid #1e2e4a;">
        <td style="padding:8px 4px;color:#6b83a8;">Alert Type</td>
        <td style="padding:8px 4px;font-weight:600;">${type.toUpperCase()}</td>
      </tr>
      <tr style="border-bottom:1px solid #1e2e4a;">
        <td style="padding:8px 4px;color:#6b83a8;">Temperature</td>
        <td style="padding:8px 4px;">${temp ?? "–"} °C</td>
      </tr>
      <tr style="border-bottom:1px solid #1e2e4a;">
        <td style="padding:8px 4px;color:#6b83a8;">Humidity</td>
        <td style="padding:8px 4px;">${hum ?? "–"} %</td>
      </tr>
      <tr style="border-bottom:1px solid #1e2e4a;">
        <td style="padding:8px 4px;color:#6b83a8;">ECG Value</td>
        <td style="padding:8px 4px;">${ecg ?? "–"}</td>
      </tr>
      <tr style="border-bottom:1px solid #1e2e4a;">
        <td style="padding:8px 4px;color:#6b83a8;">Flex 1 / Flex 2</td>
        <td style="padding:8px 4px;">${flex1 ?? "–"} / ${flex2 ?? "–"}</td>
      </tr>
      <tr style="border-bottom:1px solid #1e2e4a;">
        <td style="padding:8px 4px;color:#6b83a8;">Device IP</td>
        <td style="padding:8px 4px;">${ip ?? "–"}</td>
      </tr>
      <tr>
        <td style="padding:8px 4px;color:#6b83a8;">Uptime</td>
        <td style="padding:8px 4px;">${uptime ?? "–"} s</td>
      </tr>
    </table>
    <p style="margin:20px 0 0;font-size:12px;color:#3d5278;">
      Sent automatically by Paramov v2.1 · ${new Date().toUTCString()}
    </p>
  </div>
</div>`;

  // ---------- Send email ----------
  try {
    const transporter = nodemailer.createTransport({
      host:   process.env.SMTP_HOST,
      port:   parseInt(process.env.SMTP_PORT || "465"),
      secure: parseInt(process.env.SMTP_PORT || "465") === 465,
      auth: {
        user: process.env.SMTP_USER,
        pass: process.env.SMTP_PASS,
      },
    });

    await transporter.sendMail({
      from:    `"Paramov Monitor" <${process.env.SMTP_USER}>`,
      to:      process.env.ALERT_TO,
      subject,
      html,
    });

    return res.status(200).json({ ok: true, sent: true });
  } catch (err) {
    console.error("SMTP error:", err);
    return res.status(500).json({ error: "Failed to send email", detail: err.message });
  }
}
