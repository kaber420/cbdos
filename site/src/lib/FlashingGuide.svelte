<script lang="ts">
  import WebFlasher from './WebFlasher.svelte';
</script>

<section id="flashing" class="flashing-section">
  <div class="container">
    <div class="section-header">
      <span class="section-tag">// INSTALADOR WEB</span>
      <h2 class="section-title">Instalador CBDos</h2>
      <p class="section-desc">
        Elige tu placa, descarga el <code>merged-bin</code> oficial y flashéalo por USB-C desde Chrome o Edge.
      </p>
    </div>

    <WebFlasher />

    <p class="manual-note">
      ¿Buscas compilar desde código fuente o usar <code>idf.py</code> / <code>pio</code>?
      Consulta los <a href="#/manuales">Manuales del Sistema</a>.
    </p>
  </div>
</section>

<style>
  .flashing-section {
    padding: 4rem 0 5rem;
    position: relative;
  }

  .section-desc code,
  .manual-note code {
    font-family: var(--font-mono);
    font-size: 0.85em;
    color: var(--cyan-core);
  }

  .manual-note {
    text-align: center;
    font-size: 0.85rem;
    color: var(--text-muted);
    margin-top: 1.5rem;
  }

  .manual-note a {
    color: var(--cyan-core);
    font-weight: 600;
    text-decoration: underline;
    text-underline-offset: 3px;
  }
</style>
