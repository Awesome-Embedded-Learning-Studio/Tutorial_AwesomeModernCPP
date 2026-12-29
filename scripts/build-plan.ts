interface VolumeTask {
  id: string
  cached: boolean
}

// Approximate relative costs from CI. Every VitePress process also bundles the theme.
function weight(id: string): number {
  const volume = id.replace(/-en$/, '')
  if (volume === 'vol8') return 8
  if (['vol1', 'vol5'].includes(volume)) return 4
  if (['vol2', 'vol3', 'vol7', 'compilation'].includes(volume)) return 3
  return 1
}

export function planBuild(tasks: VolumeTask[]) {
  const queue = tasks.filter(t => !t.cached).sort((a, b) => weight(b.id) - weight(a.id))
  const groups = Array.from({ length: Math.min(8, queue.length) }, (_, i) => ({
    name: `group-${i + 1}`, ids: [] as string[], cost: 0,
  }))
  for (const { id } of queue) {
    const group = groups.reduce((a, b) => a.cost <= b.cost ? a : b)
    group.ids.push(id)
    group.cost += weight(id)
  }
  return [{ name: 'root', ids: 'root' }, ...groups.map(g => ({ name: g.name, ids: g.ids.join(',') }))]
}

export function selectTasks<T extends VolumeTask>(tasks: T[], ids: string): T[] {
  const wanted = ids.split(',')
  const selected = tasks.filter(t => wanted.includes(t.id))
  if (selected.length !== wanted.length) throw new Error(`Unknown or duplicate volume in ${ids}`)
  return selected
}
