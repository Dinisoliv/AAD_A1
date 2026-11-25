//
// AAD_A1 --- WebAssembly version: one Web Worker = one core searching its own counters (see index.html)
//
// messages from the page:
//   { cmd: 'engines', simd }                           -> { type: 'engines', engines: [ { name, batch } ] }
//   { cmd: 'init', simd, name, bytes, zeroBits }       -> { type: 'ready', info } or { type: 'error', message }
//   { cmd: 'run', engine, start, batch, index, workers, stopOnHit }
//       searches batch k of this worker = counters start + (k * workers + index) * batch ... (+ batch - 1), forever;
//       after each batch -> { type: 'progress', attempts }; with stopOnHit (search mode), on a hit ->
//       { type: 'hit', counter, hex, bytes } and stops; without it (benchmark mode) hits do not stop the run
//       (the page stops the other workers with terminate(), so the loop needs no stop message)
//

let M = null;

async function load(simd)
{
  if(M !== null)
    return;
  importScripts(simd ? 'build/aad_wasm_simd.js' : 'build/aad_wasm.js');
  M = await createAadModule({ locateFile: (file) => 'build/' + file });
  M.FS.mkdir('/in');
}

self.onmessage = async (event) => {
  const m = event.data;
  try
  {
    await load(m.simd);
    if(m.cmd === 'engines')
    {
      const n = M.ccall('aad_n_engines','number',[],[]);
      const engines = [];
      for(let i = 0;i < n;i++)
        engines.push({ name: M.ccall('aad_engine_name','string',['number'],[i]),
                       batch: M.ccall('aad_engine_batch','number',['number'],[i]) });
      self.postMessage({ type: 'engines', engines });
    }
    else if(m.cmd === 'init')
    {
      const path = '/in/' + m.name;
      M.FS.writeFile(path,new Uint8Array(m.bytes));
      if(M.ccall('aad_prepare','number',['string','number'],[path,m.zeroBits]) < 0)
        self.postMessage({ type: 'error', message: 'this file type is not supported (or the file is not valid): ' + m.name });
      else
        self.postMessage({ type: 'ready', info: M.ccall('aad_job_info','string',[],[]) });
    }
    else if(m.cmd === 'run')
    {
      const search = M.cwrap('aad_search','number',['number','number','number']);
      for(let k = 0;;k++)
      {
        const first = m.start + (k * m.workers + m.index) * m.batch;
        const n = search(m.engine,first,m.batch);
        if(n < 0)
        {
          self.postMessage({ type: 'error', message: 'search failed' });
          return;
        }
        self.postMessage({ type: 'progress', attempts: m.batch });
        if(n > 0 && m.stopOnHit) // search mode; in benchmark mode the hits are only counted (the run must last its time)
        {
          const counter = M.ccall('aad_hit','number',['number'],[0]);
          const hex = M.ccall('aad_save','string',['number','string'],[counter,'/out']);
          const bytes = M.FS.readFile('/out');
          self.postMessage({ type: 'hit', counter, hex, bytes },[bytes.buffer]);
          return;
        }
      }
    }
  }
  catch(e)
  {
    self.postMessage({ type: 'error', message: String(e) });
  }
};
