<script lang="ts">
  import { onMount } from 'svelte';
  import { BOARDS, findBoard } from './boards';
  import { fetchReleasesRaw, buildFirmwareList, formatSize, type FirmwareFile, type GhRelease } from './firmware';

  // --- Selección de placa y versión (escalable a cualquier cantidad de boards/releases) ---
  let boardId = $state('jc1060p470');
  const board = $derived(findBoard(boardId));

  let allReleases = $state<GhRelease[]>([]);
  let cacheInfo = $state<string>('');
  const CACHE_KEY = 'cbdos-releases-v1';
  const CACHE_TTL_MS = 30 * 60 * 1000;

  let files = $state<FirmwareFile[]>([]);
  let loading = $state(false);
  let listError = $state<string | null>(null);
  let selectedIdx = $state(0);
  const selected = $derived(files[selectedIdx] ?? null);

  // Detección en caliente (solo banner, cero resets)
  interface Installed { board: string; soc: string; ver: string; raw: string }
  let installed = $state<Installed | null>(null);
  let detecting = $state(false);
  let detectError = $state<string | null>(null);

  // Flasheo local (.bin @0x0 — cero CORS, cero proxies externos)
  let localFile = $state<File | null>(null);
  let localSha256 = $state<string | null>(null);
  let dragOver = $state(false);
  let fileInputEl: HTMLInputElement | null = $state(null);
  let noReset = $state(false);
  let debugMode = $state(false);
  let consoleEl: HTMLDivElement | null = $state(null);
  let flashing = $state(false);
  let flashProgress = $state(0);
  let logLines = $state<string[]>([]);
  let done = $state<string | null>(null);
  let flashError = $state<string | null>(null);

  const serialOK = typeof navigator !== 'undefined' && 'serial' in navigator;
  const BANNER_RE = /CBDOS:BOARD=(\S+)\s+SOC=(\S+)(?:\s+(?:SILICON|REV)=\S+)?\s+VER=(\S+)/;

  function resolveBoardIdFromBanner(rawBoard: string): string | null {
    const up = rawBoard.toLowerCase();
    if (up.includes('jc1060')) return 'jc1060p470';
    if (up.includes('jc4880')) return 'jc4880p443';
    if (up.includes('jc3248')) return 'jc3248w535';
    return null;
  }

  function log(msg: string) {
    const t = new Date().toLocaleTimeString('es-MX', { hour12: false });
    logLines = [...logLines.slice(-200), `[${t}] ${msg}`];
  }

  $effect(() => {
    logLines.length;
    if (consoleEl) consoleEl.scrollTop = consoleEl.scrollHeight;
  });

  async function applyFilter() {
    listError = null;
    files = await buildFirmwareList(allReleases, board);
    selectedIdx = 0;
    if (files.length === 0) {
      listError = `No hay firmwares publicados para ${board.boardId} (${board.soc}).`;
    }
  }

  async function refreshReleases(force = false) {
    if (loading) return;
    loading = true;
    listError = null;
    try {
      if (!force) {
        try {
          const cached = JSON.parse(localStorage.getItem(CACHE_KEY) ?? 'null');
          if (cached && Date.now() - cached.ts < CACHE_TTL_MS) {
            allReleases = cached.data;
            const min = Math.max(1, Math.round((Date.now() - cached.ts) / 60000));
            cacheInfo = `Cache (${min} min)`;
            await applyFilter();
            return;
          }
        } catch { /* cache inválida */ }
      }
      log('Consultando Releases de GitHub…');
      const res = await fetchReleasesRaw();
      if (res.error) {
        listError = res.error;
        files = [];
        log(res.error);
        return;
      }
      allReleases = res.releases;
      try {
        localStorage.setItem(CACHE_KEY, JSON.stringify({ ts: Date.now(), data: res.releases }));
      } catch { /* noop */ }
      cacheInfo = 'Actualizado';
      await applyFilter();
      log(`Releases cargados: ${allReleases.length} (${files.length} para ${board.boardId}).`);
    } finally {
      loading = false;
    }
  }

  onMount(() => {
    log('Instalador Web v2.2 listo (esptool-js 0.8.1).');
    refreshReleases(false);
  });

  function selectBoard(id: string) {
    if (id === boardId) return;
    boardId = id;
    selectedIdx = 0;
    installed = null;
    detectError = null;
    done = null;
    flashError = null;
    applyFilter();
  }

  const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

  async function closeQuiet(port: any) {
    try { await port?.close(); } catch { /* noop */ }
  }

  async function pickPort(): Promise<any> {
    try {
      const ports = await (navigator as any).serial.getPorts();
      if (ports.length === 1) return ports[0];
    } catch { /* noop */ }
    return await (navigator as any).serial.requestPort();
  }

  async function readBanner(port: any, ms: number): Promise<RegExpMatchArray | null> {
    const decoder = new TextDecoder();
    let buf = '';
    let sent = 0;
    const start = Date.now();
    let reader: any = null;
    let writer: any = null;
    try {
      if (!port.readable || !port.writable) return null;
      reader = port.readable.getReader();
      writer = port.writable.getWriter();
      const sendQuery = async () => {
        try {
          await writer.write(new TextEncoder().encode('CBDOS:VERSION?\n'));
          sent++;
        } catch { /* noop */ }
      };
      await sendQuery();
      while (Date.now() - start < ms) {
        let value: Uint8Array | undefined;
        try {
          const r = await Promise.race([
            reader.read(),
            sleep(500).then(() => ({ value: undefined, done: false })),
          ]);
          if ((r as { done: boolean }).done) break;
          value = (r as { value: Uint8Array | undefined }).value;
        } catch {
          break;
        }
        if (value) {
          buf += decoder.decode(value, { stream: true });
          const m = buf.match(BANNER_RE);
          if (m) return m;
        } else if (sent < 3 && Date.now() - start > sent * 1200) {
          await sendQuery();
        }
      }
      return null;
    } finally {
      try { reader?.releaseLock(); } catch { /* noop */ }
      try { writer?.releaseLock(); } catch { /* noop */ }
    }
  }

  async function detectInstalled() {
    if (!serialOK || detecting) return;
    detecting = true;
    detectError = null;
    installed = null;
    let port: any = null;
    try {
      port = await pickPort();
      await port.open({ baudRate: 115200 });
      log('Leyendo banner CBDOS:VERSION? en caliente…');
      const m = await readBanner(port, 4500);
      if (m) {
        installed = { board: m[1], soc: m[2], ver: m[3], raw: m[0] };
        const matchedId = resolveBoardIdFromBanner(m[1]);
        if (matchedId && matchedId !== boardId) {
          boardId = matchedId;
          await applyFilter();
        }
        log(`Detectado: ${m[0]}`);
      } else {
        detectError = 'Sin respuesta del banner en caliente. Elige la placa manualmente.';
        log(detectError);
      }
    } catch (e: any) {
      if (e?.name !== 'NotFoundError') {
        detectError = `No se pudo abrir el puerto: ${e?.message ?? e}`;
        log(detectError);
      }
    } finally {
      await closeQuiet(port);
      detecting = false;
    }
  }

  function expectedSha(): string | null {
    const raw = selected?.ini?.['sha256']?.trim().toLowerCase();
    return raw && raw.length === 64 ? raw : null;
  }

  function shaMatchStatus(): 'match' | 'mismatch' | 'unknown' {
    if (!localSha256) return 'unknown';
    const exp = expectedSha();
    if (!exp) return 'unknown';
    return localSha256 === exp ? 'match' : 'mismatch';
  }

  async function loadLocalFile(f: File | null) {
    done = null;
    flashError = null;
    localSha256 = null;
    localFile = f;
    if (!f) return;
    log(`Archivo: ${f.name} (${formatSize(f.size)})`);
    try {
      const buf = await f.arrayBuffer();
      const digest = await crypto.subtle.digest('SHA-256', buf);
      const hex = Array.from(new Uint8Array(digest))
        .map((b) => b.toString(16).padStart(2, '0'))
        .join('');
      localSha256 = hex;
      const status = shaMatchStatus();
      if (status === 'match') {
        log(`SHA-256 verificado OK (${hex.slice(0, 12)}…)`);
      } else if (status === 'mismatch') {
        log(`AVISO: SHA-256 (${hex.slice(0, 12)}…) no coincide con el .ini seleccionado.`);
      } else {
        log(`SHA-256: ${hex.slice(0, 12)}…`);
      }
    } catch { /* crypto.subtle opcional */ }
  }

  function onLocalFilePicked(e: Event) {
    const input = e.currentTarget as HTMLInputElement;
    loadLocalFile(input.files?.[0] ?? null);
  }

  function onDrop(e: DragEvent) {
    e.preventDefault();
    dragOver = false;
    const f = e.dataTransfer?.files?.[0] ?? null;
    if (f) loadLocalFile(f);
  }

  async function flashLocalFile() {
    if (!localFile || flashing) return;
    if (!serialOK) {
      flashError = 'Tu navegador no soporta WebSerial. Usa Chrome o Edge.';
      return;
    }
    flashing = true;
    flashProgress = 0;
    flashError = null;
    done = null;
    let transport: any = null;
    let port: any = null;
    try {
      const bin = new Uint8Array(await localFile.arrayBuffer());
      const { Transport, ESPLoader } = await import('esptool-js');
      port = await (navigator as any).serial.requestPort();
      const info = port.getInfo?.() ?? {};
      const isUsbJtag = info.usbProductId === 0x1001;
      const effectiveBaud = isUsbJtag ? 115200 : board.baud;
      transport = new Transport(port, false);
      const terminal = {
        clean: () => {},
        writeLine: (d: string) => log(d.replace(/\x1b\[[0-9;]*m/g, '')),
        write: (d: string) => log(d.replace(/\x1b\[[0-9;]*m/g, '')),
      };
      const loader = new ESPLoader({
        transport,
        baudrate: effectiveBaud,
        terminal,
        enableTracing: false,
        debugLogging: debugMode,
      });
      const resetMode = noReset ? 'no_reset' : 'default_reset';
      log(`Conectando (${board.soc} @${effectiveBaud}${isUsbJtag ? ' USB-JTAG' : ''}, ${resetMode})…`);
      const chip = await loader.main(resetMode);
      const chipUp = String(chip).toUpperCase();
      const wantP4 = board.soc.toLowerCase().includes('p4');
      const wantS3 = board.soc.toLowerCase().includes('s3');
      if ((wantP4 && !chipUp.includes('P4')) || (wantS3 && !chipUp.includes('S3'))) {
        throw new Error(`SoC incompatible: conectaste "${chip}" pero elegiste ${board.soc.toUpperCase()}.`);
      }
      log(`Chip: ${chip}. Escribiendo @0x0…`);
      await loader.writeFlash({
        fileArray: [{ data: bin, address: 0 }],
        flashSize: 'keep',
        flashMode: 'keep',
        flashFreq: 'keep',
        eraseAll: false,
        compress: true,
        reportProgress: (_fi: number, written: number, total: number) => {
          flashProgress = Math.round((written / total) * 100);
        },
      });
      log('Verificado. Reiniciando…');
      await loader.after('hard_reset');
      done = `${localFile.name} flasheado al 100 %. La placa está reiniciando.`;
      log(done);
    } catch (e: any) {
      if (e?.name === 'NotFoundError') {
        log('Selección de puerto cancelada.');
      } else {
        flashError = `Falló el flasheo: ${e?.message ?? e}`;
        log(flashError);
      }
    } finally {
      try { await transport?.disconnect(); } catch { /* noop */ }
      try { await port?.close(); } catch { /* noop */ }
      flashing = false;
    }
  }
</script>

<div class="webflasher cyber-card">
  <div class="wf-top">
    <span class="badge badge-green">● Instalador Web v2.2</span>
    <span class="engine-tag">esptool-js 0.8.1</span>
  </div>
  {#if !serialOK}
    <div class="warn">
      ⚠ Tu navegador no soporta WebSerial. Puedes descargar el <code>.bin</code>, pero para flashear usa Chrome o Edge.
    </div>
  {/if}

  <!-- Fila compacta y escalable: Placa + Versión -->
  <div class="selectors-grid">
    <div class="field">
      <label class="lbl" for="board-select">1. PLACA</label>
      <div class="control-row">
        <select
          id="board-select"
          value={boardId}
          onchange={(e) => selectBoard((e.currentTarget as HTMLSelectElement).value)}
          disabled={flashing}
        >
          {#each BOARDS as b}
            <option value={b.boardId}>{b.name} — {b.boardId} ({b.soc})</option>
          {/each}
        </select>
        <button
          class="btn btn-secondary icon-btn"
          onclick={detectInstalled}
          disabled={!serialOK || detecting || flashing}
          title="Detectar placa conectada (solo lectura en caliente)"
        >
          {detecting ? '…' : '🔌 Detectar'}
        </button>
      </div>
      {#if installed}
        <div class="status-pill ok-pill">{installed.raw}</div>
      {:else if detectError}
        <div class="status-pill err-pill">{detectError}</div>
      {/if}
    </div>

    <div class="field">
      <label class="lbl" for="version-select">
        2. VERSIÓN {#if cacheInfo}<span class="cache-note">· {cacheInfo}</span>{/if}
      </label>
      <div class="control-row">
        <select
          id="version-select"
          bind:value={selectedIdx}
          disabled={loading || files.length === 0 || flashing}
        >
          {#if loading}
            <option value={0}>Cargando releases…</option>
          {:else if files.length === 0}
            <option value={0}>Sin releases para esta placa</option>
          {:else}
            {#each files as f, i}
              <option value={i}>
                v{f.version}{f.releaseTag !== `v${f.version}` ? ` (${f.releaseTag})` : ''} — {formatSize(f.size)}
              </option>
            {/each}
          {/if}
        </select>
        <button
          class="btn btn-secondary icon-btn"
          onclick={() => refreshReleases(true)}
          disabled={loading || flashing}
          title="Recargar Releases desde GitHub"
        >
          {loading ? '…' : '↻'}
        </button>
      </div>
      {#if selected}
        <div class="dl-row">
          <a class="btn btn-secondary dl-btn" href={selected.downloadUrl} download={selected.fileName}>
            ⬇ Descargar .bin
          </a>
          {#if selected.iniUrl}
            <a class="btn btn-secondary dl-btn" href={selected.iniUrl} download>.ini</a>
          {/if}
          <span class="dl-meta">{new Date(selected.publishedAt).toLocaleDateString('es-MX')}</span>
        </div>
      {:else if listError}
        <div class="status-pill err-pill">{listError}</div>
      {/if}
    </div>
  </div>

  <!-- Zona Drag & Drop + Flasheo local @0x0 -->
  <div class="flash-box">
    <span class="lbl">3. FLASHEAR ARCHIVO .BIN EN 0x0</span>
    <input
      type="file"
      accept=".bin"
      bind:this={fileInputEl}
      onchange={onLocalFilePicked}
      hidden
    />
    <button
      type="button"
      class="dropzone"
      class:over={dragOver}
      class:has-file={!!localFile}
      onclick={() => !flashing && fileInputEl?.click()}
      ondragover={(e) => { e.preventDefault(); dragOver = true; }}
      ondragleave={() => { dragOver = false; }}
      ondrop={onDrop}
      disabled={flashing}
    >
      {#if localFile}
        <strong>{localFile.name}</strong>
        <span class="dz-meta">
          {formatSize(localFile.size)}
          {#if shaMatchStatus() === 'match'}
            · <span class="sha-ok">✓ SHA-256 verificado</span>
          {:else if shaMatchStatus() === 'mismatch'}
            · <span class="sha-warn">⚠ SHA-256 distinto al .ini</span>
          {:else if localSha256}
            · <code>{localSha256.slice(0, 12)}…</code>
          {/if}
        </span>
      {:else}
        <strong>Arrastra aquí el archivo <code>*-merged.bin</code> o haz clic para elegirlo</strong>
        <span class="dz-meta">Se lee directo desde tu disco (sin servidores ni bloqueos CORS).</span>
      {/if}
    </button>

    <div class="flash-actions">
      <div class="flash-opts">
        <label class="no-reset-opt">
          <input type="checkbox" bind:checked={noReset} disabled={flashing} />
          <span>Ya en modo download (<code>no_reset</code>)</span>
        </label>
        <label class="no-reset-opt">
          <input type="checkbox" bind:checked={debugMode} disabled={flashing} />
          <span>Debug</span>
        </label>
      </div>
      <button
        class="btn btn-primary flash-btn"
        onclick={flashLocalFile}
        disabled={!localFile || !serialOK || flashing}
      >
        {flashing ? `Flasheando ${flashProgress}%…` : '⚡ Flashear @0x0'}
      </button>
    </div>

    {#if flashing}
      <div class="progress"><div class="bar" style="width: {flashProgress}%"></div></div>
    {/if}
    {#if done}<p class="ok">✓ {done}</p>{/if}
    {#if flashError}<p class="err">{flashError}</p>{/if}
  </div>

  <!-- Consola compacta -->
  <div class="console">
    <div class="console-head">
      <span class="lbl">// CONSOLA</span>
      {#if selected?.notes}
        <details class="notes">
          <summary>Notas {selected.releaseTag}</summary>
          <pre>{selected.notes.slice(0, 2000)}</pre>
        </details>
      {/if}
    </div>
    <div class="console-body" bind:this={consoleEl}>
      {#each logLines as l}<div>{l}</div>{/each}
      {#if logLines.length === 0}<div class="muted">Listo.</div>{/if}
    </div>
  </div>
</div>

<style>
  .webflasher {
    padding: 1.8rem;
    max-width: 860px;
    margin: 0 auto;
    display: flex;
    flex-direction: column;
    gap: 1.4rem;
  }

  .wf-top {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 0.75rem;
    flex-wrap: wrap;
  }

  .engine-tag {
    font-family: var(--font-mono);
    font-size: 0.72rem;
    color: var(--text-dim);
  }

  .warn {
    background: rgba(255, 176, 32, 0.08);
    border: 1px solid rgba(255, 176, 32, 0.3);
    color: var(--amber-core);
    padding: 0.75rem 1rem;
    border-radius: var(--radius-sm);
    font-size: 0.85rem;
  }

  .selectors-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(280px, 1fr));
    gap: 1.2rem;
  }

  .field {
    display: flex;
    flex-direction: column;
    gap: 0.45rem;
  }

  .lbl {
    font-family: var(--font-mono);
    font-size: 0.72rem;
    letter-spacing: 0.04em;
    color: var(--green-matrix);
  }

  .cache-note {
    color: var(--text-dim);
    text-transform: none;
  }

  .control-row {
    display: flex;
    gap: 0.5rem;
    align-items: stretch;
  }

  select {
    flex: 1;
    min-width: 0;
    background: rgba(10, 15, 25, 0.85);
    color: var(--text-main);
    border: 1px solid var(--border-subtle);
    border-radius: var(--radius-sm);
    padding: 0.65rem 0.75rem;
    font-family: var(--font-mono);
    font-size: 0.82rem;
    cursor: pointer;
  }

  select:focus {
    outline: none;
    border-color: var(--cyan-core);
  }

  .icon-btn {
    padding: 0.55rem 0.85rem;
    white-space: nowrap;
    font-size: 0.82rem;
  }

  .dl-row {
    display: flex;
    align-items: center;
    gap: 0.5rem;
    flex-wrap: wrap;
  }

  .dl-btn {
    padding: 0.35rem 0.75rem;
    font-size: 0.78rem;
  }

  .dl-meta {
    font-family: var(--font-mono);
    font-size: 0.72rem;
    color: var(--text-dim);
  }

  .status-pill {
    font-family: var(--font-mono);
    font-size: 0.72rem;
    padding: 0.3rem 0.6rem;
    border-radius: var(--radius-sm);
    word-break: break-all;
  }

  .ok-pill {
    color: var(--cyan-core);
    background: rgba(0, 229, 255, 0.08);
    border: 1px solid rgba(0, 229, 255, 0.25);
  }

  .err-pill {
    color: #ff6b6b;
    background: rgba(255, 107, 107, 0.08);
    border: 1px solid rgba(255, 107, 107, 0.25);
  }

  .flash-box {
    display: flex;
    flex-direction: column;
    gap: 0.8rem;
  }

  .dropzone {
    width: 100%;
    padding: 1.4rem 1rem;
    border-radius: var(--radius-md);
    border: 1.5px dashed var(--border-subtle);
    background: rgba(10, 15, 25, 0.5);
    color: var(--text-main);
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 0.35rem;
    cursor: pointer;
    transition: border-color 0.2s, background 0.2s;
    text-align: center;
  }

  .dropzone:hover,
  .dropzone.over {
    border-color: var(--cyan-core);
    background: var(--cyan-dim);
  }

  .dropzone.has-file {
    border-style: solid;
    border-color: rgba(0, 229, 255, 0.45);
  }

  .dropzone code {
    font-family: var(--font-mono);
    color: var(--cyan-core);
    font-size: 0.85em;
  }

  .dz-meta {
    font-family: var(--font-mono);
    font-size: 0.75rem;
    color: var(--text-muted);
  }

  .sha-ok { color: var(--green-matrix); }
  .sha-warn { color: var(--amber-core); }

  .flash-actions {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 1rem;
    flex-wrap: wrap;
  }

  .flash-opts {
    display: flex;
    align-items: center;
    gap: 1rem;
    flex-wrap: wrap;
  }

  .no-reset-opt {
    display: flex;
    align-items: center;
    gap: 0.45rem;
    font-size: 0.82rem;
    color: var(--text-muted);
    cursor: pointer;
  }

  .no-reset-opt code {
    font-family: var(--font-mono);
    color: var(--cyan-core);
  }

  .flash-btn {
    min-width: 190px;
  }

  .progress {
    height: 8px;
    background: rgba(255, 255, 255, 0.06);
    border-radius: 4px;
    overflow: hidden;
  }

  .bar {
    height: 100%;
    background: var(--cyan-core);
    box-shadow: 0 0 12px var(--cyan-glow);
    transition: width 0.2s;
  }

  .ok { color: var(--green-matrix); font-size: 0.88rem; }
  .err { color: #ff6b6b; font-size: 0.85rem; }
  .muted { color: var(--text-muted); font-size: 0.8rem; }

  .console-head {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 0.4rem;
    gap: 0.8rem;
  }

  .notes {
    font-size: 0.75rem;
    color: var(--text-muted);
  }

  .notes summary {
    cursor: pointer;
    color: var(--cyan-core);
  }

  .notes pre {
    white-space: pre-wrap;
    font-size: 0.72rem;
    max-height: 160px;
    overflow: auto;
    margin-top: 0.4rem;
    padding: 0.6rem;
    background: rgba(0, 0, 0, 0.45);
    border-radius: var(--radius-sm);
  }

  .console-body {
    background: rgba(0, 0, 0, 0.7);
    border: 1px solid var(--border-subtle);
    border-radius: var(--radius-sm);
    padding: 0.7rem 0.9rem;
    font-family: var(--font-mono);
    font-size: 0.73rem;
    line-height: 1.5;
    max-height: 190px;
    overflow-y: auto;
  }
</style>
