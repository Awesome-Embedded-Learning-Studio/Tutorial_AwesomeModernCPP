import { computed } from 'vue'
import { useLabText } from './useLabText'
import images from './cppos.json'

// The image importer regenerates cppos.json. Keep both the course map and the
// terminal picker tied to the same preset IDs, regardless of their position.
const titles: Record<string, string> = {
  'ch01-boot': 'Getting the Kernel Running',
  'ch02-frames': 'Managing Physical Memory',
  'ch03-sv39': 'Adding Virtual Memory to the Kernel',
  'ch04-user-trap': 'Entering User Mode for the First Time',
  'ch05-elf': 'Loading a Real Program',
  'ch06-syscalls': 'Letting Programs Ask the Kernel for Help',
  'ch07-processes': 'Letting Multiple Processes Take Turns',
  'ch08-wait': 'Waiting for a Program to Finish',
  'ch09-preempt': 'Keeping One Program from Hogging the CPU',
  'ch10-ramfs': 'Giving Programs a Home',
  'ch11-files': 'Reading and Writing Our Own Files',
  'ch12-shell': 'Writing Our Own Shell',
  'ch13-isolation': 'What Happens to the Other Programs When One Goes Wrong',
}

export function useCpposStations() {
  const { t } = useLabText()
  return computed(() => images.presets.map(item => {
    const number = Number(item.id.slice(2, 4))
    const title = t(item.label.split('：')[1], titles[item.id] ?? item.id)
    const label = t(item.label, `Station ${number}: ${title}`)
    const picker = item.id === 'ch13-isolation' ? t('第 13 站：进程隔离', 'Station 13: Process Isolation') : label
    return { item, title, picker, run: t(`运行${label}`, `Run ${label}`) }
  }))
}
