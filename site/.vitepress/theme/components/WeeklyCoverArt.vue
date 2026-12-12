<script setup lang="ts">
import ThemeCoverArt from './theme-slots/ThemeCoverArt.vue'

// 站点层周练封面壳：把期号、标题眉脚叠在 cover-art 主题组件之上。
defineProps<{ issue: string }>()
</script>

<template>
  <ThemeCoverArt :issue="issue">
    <template #caption>
      <div class="weekly-art__caption"><span>THE WEEKLY PRACTICE</span><span>↗</span></div>
    </template>
    <template #overlay>
      <span class="weekly-art__number">{{ issue }}</span>
    </template>
    <template #footer>
      <div class="weekly-art__footer"><span>THINK. WRITE. ITERATE.</span><span>● C++</span></div>
    </template>
  </ThemeCoverArt>
</template>
