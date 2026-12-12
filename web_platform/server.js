const http = require('http');
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { spawn } = require('child_process');

const PORT = 5000;
const PROJECT_ROOT = path.resolve(__dirname, '..');
const PUBLIC_DIR = path.join(__dirname, 'public');
const JOBS_DIR = path.join(__dirname, 'jobs');
const OUTPUTS_DIR = path.join(__dirname, 'outputs');

fs.mkdirSync(JOBS_DIR, { recursive: true });
fs.mkdirSync(OUTPUTS_DIR, { recursive: true });

const SERVER_SECRET = crypto.randomBytes(32).toString('hex');
const sessions = new Map(); // sid -> { csrf, createdAt, releases: [], activity: [], lastBuildAt: 0 }
const jobs = new Map();     // jobId -> { id, sid, brandName, exeName, version, status, logs: [], downloadUrl, createdAt }
const buildQueue = [];
let activeBuilds = 0;
const MAX_CONCURRENT_BUILDS = 2;

function getMingwPath() {
  const winlibs = path.join(
    process.env.LOCALAPPDATA || '',
    'Microsoft', 'WinGet', 'Packages',
    'BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe',
    'mingw64', 'bin'
  );
  if (fs.existsSync(path.join(winlibs, 'g++.exe'))) return winlibs;
  return '';
}

function signValue(val) {
  return crypto.createHmac('sha256', SERVER_SECRET).update(val).digest('hex');
}

function parseCookies(req) {
  const out = {};
  const raw = req.headers.cookie || '';
  raw.split(';').forEach(p => {
    const idx = p.indexOf('=');
    if (idx > 0) out[p.slice(0, idx).trim()] = decodeURIComponent(p.slice(idx + 1).trim());
  });
  return out;
}

function getOrCreateSession(req, res) {
  const cookies = parseCookies(req);
  let sid = cookies.sid;
  if (sid && sessions.has(sid)) {
    return { sid, session: sessions.get(sid) };
  }
  sid = crypto.randomBytes(24).toString('hex');
  const csrf = crypto.randomBytes(16).toString('hex');
  const session = {
    csrf,
    createdAt: new Date().toISOString(),
    releases: [],
    activity: [{ ts: new Date().toISOString(), event: 'Session created', jobId: '-' }],
    lastBuildAt: 0
  };
  sessions.set(sid, session);
  res.setHeader('Set-Cookie', `sid=${sid}; HttpOnly; SameSite=Lax; Path=/`);
  return { sid, session };
}

function addActivity(session, event, jobId = '-') {
  session.activity.unshift({ ts: new Date().toISOString(), event, jobId });
  if (session.activity.length > 50) session.activity.pop();
}

function sanitizeText(s, maxLen = 40) {
  return String(s || '').replace(/[^a-zA-Z0-9 _\-\.']/g, '').trim().slice(0, maxLen);
}

function sanitizeExeName(s) {
  const clean = String(s || '').replace(/\.exe$/i, '').replace(/[^a-zA-Z0-9_\- ]/g, '').trim().slice(0, 32);
  return clean || 'DICTATORS';
}

function escapeCppString(s) {
  return String(s || '').replace(/\\/g, '\\\\').replace(/"/g, '\\"');
}

function appendLog(job, msg) {
  const line = `[${new Date().toLocaleTimeString()}] ${msg}`;
  job.logs.push(line);
}

function runCmd(cmd, args, cwd, env) {
  return new Promise((resolve, reject) => {
    const proc = spawn(cmd, args, { cwd, env, windowsHide: true });
    let stderr = '';
    proc.stderr.on('data', d => { stderr += d.toString(); });
    proc.on('close', code => {
      if (code === 0) resolve();
      else reject(new Error(stderr.slice(-600) || `Exit code ${code}`));
    });
    proc.on('error', err => reject(err));
  });
}

function patchBinarySlot(buf, marker, value) {
  const idx = buf.indexOf(marker, 0, 'ascii');
  if (idx === -1) return false;
  const valBuf = Buffer.from(String(value || ''), 'utf8');
  const maxLen = marker.length;
  buf.fill(0, idx, idx + maxLen);
  valBuf.copy(buf, idx, 0, Math.min(valBuf.length, maxLen - 1));
  return true;
}

async function processBuildJob(job, creds) {
  const session = sessions.get(job.sid);
  const outDir = path.join(OUTPUTS_DIR, job.sid, job.id);
  fs.mkdirSync(outDir, { recursive: true });

  try {
    job.status = 'BUILDING';
    appendLog(job, `Build initialized (Job ID: ${job.id})`);
    appendLog(job, `Configuration validated: Brand="${job.brandName}", Output="${job.exeName}.exe", Version="${job.version}"`);

    const templateExe = path.join(PROJECT_ROOT, 'template', 'XTREME.exe');
    if (!fs.existsSync(templateExe)) {
      throw new Error('Template binary not found');
    }

    const exeBuf = Buffer.from(fs.readFileSync(templateExe));
    patchBinarySlot(exeBuf, 'ZYREX_BRAND_PAD_00000000000000000000000000000000', job.brandName);
    patchBinarySlot(exeBuf, 'ZYREX_UIBRAND_PAD_000000000000000000000000000000', job.brandName);
    patchBinarySlot(exeBuf, 'ZYREX_SUB_PAD_0000000000000000000000000000000000', job.customInfo || 'v2.4 (x64)');
    patchBinarySlot(exeBuf, 'ZYREX_KANAME_PAD_0000000000000000000000000000000', creds.kaName);
    patchBinarySlot(exeBuf, 'ZYREX_KAOWNER_PAD_000000000000000000000000000000', creds.kaOwner);
    patchBinarySlot(exeBuf, 'ZYREX_KASECRET_PAD_0000000000000000000000000000000000000000000000000000000000000000', creds.kaSecret);
    patchBinarySlot(exeBuf, 'ZYREX_KAVER_PAD_0000000000000000', creds.kaVersion || job.version);
    creds.kaSecret = '';

    appendLog(job, 'Branding applied to executable');
    appendLog(job, 'KeyAuth configuration applied (credentials isolated, secret protected)');

    const outExe = path.join(outDir, `${job.exeName}.exe`);
    fs.writeFileSync(outExe, exeBuf);

    const stat = fs.statSync(outExe);
    if (!stat.isFile() || stat.size < 100000) throw new Error('Generated EXE validation failed');
    appendLog(job, `EXE validation completed (${(stat.size / (1024 * 1024)).toFixed(2)} MB)`);

    const exp = Date.now() + 3600 * 1000;
    const sig = signValue(`${job.sid}:${job.id}:${exp}`);
    job.downloadUrl = `/api/download?jobId=${encodeURIComponent(job.id)}&exp=${exp}&sig=${sig}`;
    job.status = 'SUCCESS';
    appendLog(job, 'Release successful');
    appendLog(job, 'Download ready');

    if (session) {
      session.releases.unshift({
        jobId: job.id,
        brandName: job.brandName,
        exeName: `${job.exeName}.exe`,
        version: job.version,
        date: job.createdAt,
        status: 'SUCCESS',
        downloadUrl: job.downloadUrl
      });
      addActivity(session, 'Build completed', job.id);
    }
  } catch (err) {
    job.status = 'FAILED';
    appendLog(job, `Build failed: ${err.message}`);
    if (session) addActivity(session, 'Build failed', job.id);
  } finally {
    activeBuilds--;
    pumpQueue();
  }
}

function pumpQueue() {
  while (activeBuilds < MAX_CONCURRENT_BUILDS && buildQueue.length > 0) {
    const next = buildQueue.shift();
    activeBuilds++;
    processBuildJob(next.job, next.creds);
  }
}

function readJsonBody(req) {
  return new Promise((resolve, reject) => {
    let body = '';
    req.on('data', chunk => {
      body += chunk;
      if (body.length > 1024 * 1024) reject(new Error('Payload too large'));
    });
    req.on('end', () => {
      try { resolve(JSON.parse(body || '{}')); }
      catch { reject(new Error('Invalid JSON')); }
    });
  });
}

const server = http.createServer(async (req, res) => {
  res.setHeader('X-Content-Type-Options', 'nosniff');
  res.setHeader('X-Frame-Options', 'DENY');
  res.setHeader('Referrer-Policy', 'no-referrer');
  res.setHeader('Content-Security-Policy', "default-src 'self' 'unsafe-inline'; img-src 'self' data:;");
  const urlObj = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
  const pathname = urlObj.pathname;
  const { sid, session } = getOrCreateSession(req, res);

  if (req.method === 'GET' && pathname === '/') {
    const html = fs.readFileSync(path.join(PUBLIC_DIR, 'index.html'), 'utf8');
    res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
    return res.end(html);
  }

  if (req.method === 'GET' && pathname === '/bg.jpg') {
    const img = fs.readFileSync(path.join(PUBLIC_DIR, 'bg.jpg'));
    res.writeHead(200, { 'Content-Type': 'image/jpeg', 'Cache-Control': 'public, max-age=86400' });
    return res.end(img);
  }

  if (req.method === 'GET' && pathname === '/api/session') {
    res.writeHead(200, { 'Content-Type': 'application/json' });
    return res.end(JSON.stringify({ csrf: session.csrf, releases: session.releases, activity: session.activity }));
  }

  if (req.method === 'POST' && pathname === '/api/build') {
    if (req.headers['x-csrf-token'] !== session.csrf) {
      res.writeHead(403, { 'Content-Type': 'application/json' });
      return res.end(JSON.stringify({ error: 'Invalid CSRF token' }));
    }
    if (Date.now() - session.lastBuildAt < 3000) {
      res.writeHead(429, { 'Content-Type': 'application/json' });
      return res.end(JSON.stringify({ error: 'Rate limit: please wait a few seconds between builds.' }));
    }

    try {
      const data = await readJsonBody(req);
      const brandName = sanitizeText(data.brandName, 32);
      const exeName = sanitizeExeName(data.exeName);
      const version = sanitizeText(data.version || '1.0', 12) || '1.0';
      const customInfo = sanitizeText(data.customInfo || 'GHOST ARMY', 32);
      const kaName = sanitizeText(data.kaName, 40);
      const kaOwner = sanitizeText(data.kaOwner, 24);
      const kaSecret = String(data.kaSecret || '').trim();

      if (!brandName || !kaName || !kaOwner || kaSecret.length < 16) {
        res.writeHead(400, { 'Content-Type': 'application/json' });
        return res.end(JSON.stringify({ error: 'Please fill Brand Name, KeyAuth App Name, Owner ID, and valid Secret.' }));
      }

      session.lastBuildAt = Date.now();
      const jobId = crypto.randomBytes(8).toString('hex');
      const job = {
        id: jobId,
        sid,
        brandName,
        exeName,
        version,
        customInfo,
        status: 'QUEUED',
        logs: [`[${new Date().toLocaleTimeString()}] Job queued (${jobId})`],
        downloadUrl: null,
        createdAt: new Date().toISOString()
      };
      jobs.set(jobId, job);
      addActivity(session, 'Branding & KeyAuth submitted', jobId);
      addActivity(session, 'Build started', jobId);

      buildQueue.push({ job, creds: { kaName, kaOwner, kaSecret, kaVersion: version } });
      pumpQueue();

      res.writeHead(200, { 'Content-Type': 'application/json' });
      return res.end(JSON.stringify({ jobId, status: job.status }));
    } catch (e) {
      res.writeHead(400, { 'Content-Type': 'application/json' });
      return res.end(JSON.stringify({ error: e.message }));
    }
  }

  if (req.method === 'GET' && pathname.startsWith('/api/job/')) {
    const jobId = pathname.split('/').pop();
    const job = jobs.get(jobId);
    if (!job || job.sid !== sid) {
      res.writeHead(404, { 'Content-Type': 'application/json' });
      return res.end(JSON.stringify({ error: 'Build job not found' }));
    }
    res.writeHead(200, { 'Content-Type': 'application/json' });
    return res.end(JSON.stringify({ id: job.id, status: job.status, logs: job.logs, downloadUrl: job.downloadUrl }));
  }

  if (req.method === 'GET' && pathname === '/api/download') {
    const jobId = urlObj.searchParams.get('jobId') || '';
    const exp = urlObj.searchParams.get('exp') || '';
    const sig = urlObj.searchParams.get('sig') || '';
    const job = jobs.get(jobId);

    if (!job || job.sid !== sid || Date.now() > Number(exp) || signValue(`${sid}:${jobId}:${exp}`) !== sig) {
      res.writeHead(403, { 'Content-Type': 'text/plain' });
      return res.end('Unauthorized or expired download link.');
    }
    const filePath = path.join(OUTPUTS_DIR, sid, jobId, `${job.exeName}.exe`);
    if (!fs.existsSync(filePath)) {
      res.writeHead(404, { 'Content-Type': 'text/plain' });
      return res.end('Executable not found.');
    }
    addActivity(session, 'EXE downloaded', jobId);
    res.writeHead(200, {
      'Content-Type': 'application/octet-stream',
      'Content-Disposition': `attachment; filename="${job.exeName}.exe"`,
      'Content-Length': fs.statSync(filePath).size
    });
    return fs.createReadStream(filePath).pipe(res);
  }

  res.writeHead(404, { 'Content-Type': 'text/plain' });
  res.end('Not found');
});

server.listen(PORT, () => {
  console.log(`DICTATORS Public EXE Builder running on http://localhost:${PORT}`);
});
