export const levels = ['trace', 'debug', 'info', 'warn', 'error', 'critical', 'off'] as const

export function route(message: number, logger: number, sink: number) {
  if (message < logger) return '记录器过滤'
  return message < sink ? '输出目标过滤' : '写入'
}

// A single producer and a single consumer. Each tick drains before producing.
export type Policy = 'block' | 'overrun_oldest' | 'discard_new'
export const capacity = 6
export function emptyQueue() {
  return { pending: [] as number[], waiting: 0, issued: 0, written: 0, lost: 0, tick: 0 }
}

export function advance(q: ReturnType<typeof emptyQueue>, policy: Policy, produce: number, consume: number) {
  const before = q.pending.slice()
  q.tick++
  const taken = q.pending.splice(0, consume)
  q.written += taken.length
  const dropped: number[] = []
  for (let i = 0; i < produce; i++) {
    const id = q.waiting || ++q.issued
    if (q.pending.length === capacity) {
      if (policy === 'block') {
        q.waiting = id
        break
      }
      q.lost++
      if (policy === 'discard_new') {
        dropped.push(id)
        continue
      }
      dropped.push(q.pending.shift()!)
    }
    q.pending.push(id)
    q.waiting = 0
  }
  return { before, taken, dropped }
}

// Successful writes, initially empty directory, fixed encoded record size.
export const recordBytes = 16
export const fileLimit = 48
export const filenames = ['greet.log', 'greet.1.log', 'greet.2.log']
export function append(files: number[][], id: number) {
  const rotate = (files[0].length + 1) * recordBytes > fileLimit
  const removed = rotate ? files.pop()! : []
  if (rotate) files.unshift([])
  files[0].push(id)
  return { rotate, removed }
}
