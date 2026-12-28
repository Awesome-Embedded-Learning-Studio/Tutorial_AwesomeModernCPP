import { OpfsCacheBackend } from '@aels/wasm-runtime-host'
import { bindEngineWorker, EngineWorkerLogic } from '@aels/wasm-runtime-host/worker'

const logic = new EngineWorkerLogic(event => self.postMessage(event), {
  backend: new OpfsCacheBackend(),
})
bindEngineWorker(logic, self)
