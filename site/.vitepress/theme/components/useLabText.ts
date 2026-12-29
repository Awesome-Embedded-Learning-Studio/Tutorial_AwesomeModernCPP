import { computed } from 'vue'
import { useData } from 'vitepress'

/** Use the same locale for the server-rendered lab and its interactive controls. */
export function useLabText() {
  const { lang } = useData()
  const en = computed(() => lang.value.startsWith('en'))
  const t = (zh: string, english: string) => en.value ? english : zh
  return { en, t }
}
