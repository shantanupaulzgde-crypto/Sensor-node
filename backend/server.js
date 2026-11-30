const express = require('express');
const cors = require('cors');
const https = require('https');

const app = express();
const PORT = process.env.PORT || 3000;
const SELF_URL = process.env.SELF_URL || 'https://sensor-node.onrender.com/api/health';

app.use(cors());
app.use(express.json());
app.use(express.static('../frontend/public'));

let sensorData = {
  temp: 0,
  hum: 0,
  mq4: 0,
  mq7: 0,
  co2: 0,
  dist: 0,
  flow: 0,
  metal: '--',
  risk: 0,
  timestamp: new Date().toISOString()
};

let history = [];

app.post('/api/data', (req, res) => {
  const { temp, hum, mq4, mq7, co2, dist, flow, metal, risk } = req.body;

  sensorData = {
    temp: parseFloat(temp) || 0,
    hum: parseFloat(hum) || 0,
    mq4: parseFloat(mq4) || 0,
    mq7: parseFloat(mq7) || 0,
    co2: parseFloat(co2) || 0,
    dist: parseFloat(dist) || 0,
    flow: parseFloat(flow) || 0,
    metal: metal || '--',
    risk: parseFloat(risk) || 0,
    timestamp: new Date().toISOString()
  };

  history.push({ ...sensorData });
  if (history.length > 50) history.shift();

  console.log(`[${new Date().toLocaleTimeString()}] Data received:`, sensorData);
  res.json({ status: 'ok', received: sensorData });
});

app.get('/api/data', (req, res) => {
  res.json(sensorData);
});

app.get('/api/history', (req, res) => {
  res.json(history);
});

app.get('/api/health', (req, res) => {
  res.json({ status: 'online', uptime: process.uptime() });
});

app.listen(PORT, () => {
  console.log(`Sensor backend running on port ${PORT}`);
});

// Keep Render free-tier instance awake
if (process.env.NODE_ENV === 'production') {
  setInterval(() => {
    https.get(SELF_URL, (res) => {
      console.log(`[KEEP-ALIVE] Pinged self - status ${res.statusCode}`);
    }).on('error', (err) => {
      console.log('[KEEP-ALIVE] Ping failed:', err.message);
    });
  }, 10 * 60 * 1000);
}
