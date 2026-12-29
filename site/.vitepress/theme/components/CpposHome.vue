<script setup lang="ts">
import { computed, ref } from 'vue'
import { withBase } from 'vitepress'
import CpposLab from './CpposLab.vue'
import { useCpposStations } from './cpposStations'
import { useLabText } from './useLabText'

const { en, t } = useLabText()
const stations = useCpposStations()
const lab = ref<InstanceType<typeof CpposLab>>()
const chapter = (id: string) => withBase(`${en.value ? '/en' : ''}/vol8-domains/operating-system/cppos/${id}/`)
const stages = computed(() => [
  { start: 1, title: t('从开机到虚拟内存', 'From boot to virtual memory'),
    question: t('内核的第一行字是怎么打印出来的？', 'How does the kernel print its first line?') },
  { start: 4, title: t('让用户程序跑起来', 'Running user programs'),
    question: t('程序怎么请内核帮它输出一句话？', 'How can a program ask the kernel to print a message?') },
  { start: 7, title: t('进程与调度', 'Processes and scheduling'),
    question: t('一个程序忙个不停，别的程序还有机会运行吗？', 'If one program never stops, do the others get a turn?') },
  { start: 10, title: t('文件、Shell 与隔离', 'Files, the shell, and isolation'),
    question: t('敲下 hello 之后，谁去找这个程序？', 'When you type hello, who looks up the program?') },
])
</script>

<template>
  <div class="cppos-home vp-raw">
    <nav class="weekly-masthead" :aria-label="t('cppos 导航', 'cppos navigation')">
      <span class="weekly-masthead__brand">cppos <span>/ OPERATING SYSTEMS</span></span>
      <a href="#课程目录">{{ t('课程目录', 'Course map') }}</a>
      <a href="#动手之前要备好的工具">{{ t('本地搭建', 'Local setup') }}</a>
    </nav>
    <header class="cover">
      <div class="intro">
        <p class="kicker">{{ t('第八卷 · 操作系统实战', 'Volume 8 · Operating systems lab') }}</p>
        <h1 v-if="en">Build a tiny<br><span>operating system</span> in C++.</h1>
        <h1 v-else>用 C++ 写一个<br><span>小小的操作系统。</span></h1>
        <div class="actions">
          <a class="weekly-primary" :href="chapter('ch01-boot')">{{ t('从第 1 站开始', 'Start at Station 1') }} <span>→</span></a>
          <a :href="chapter('ch00-prerequisites')">{{ t('先补补 RISC-V', 'Review RISC-V') }} ↗</a>
        </div>
      </div>
      <CpposLab ref="lab" />
    </header>
    <div id="课程目录" class="weekly-section-heading">
      <h2>{{ t('课程目录', 'Course map') }} <span v-if="!en" class="weekly-mono">/ COURSE MAP</span></h2>
      <span>{{ t('点标题读教程，点 ▷ 运行这一站的内核', 'Select a title to read, or ▷ to run that kernel.') }}</span>
    </div>
    <a class="prep" :href="chapter('ch00-prerequisites')">
      <small>00</small><strong>{{ t('先把 RISC-V 和这台虚拟机认一遍', 'Getting to Know RISC-V and Our Virtual Machine') }}</strong><span>{{ t('预备知识', 'Prerequisites') }}</span> ↗
    </a>
    <div class="stages">
      <section v-for="(stage, i) in stages" :key="stage.start">
        <h3>{{ stage.title }}</h3>
        <p>{{ stage.question }}</p>
        <div v-for="{ item, title, run } in stations.slice(stage.start - 1, (stages[i + 1]?.start ?? stations.length + 1) - 1)"
          :key="item.id" class="station">
          <a :href="chapter(item.id)"><small>{{ item.id.slice(2, 4) }}</small>{{ title }}</a>
          <button :title="run" :aria-label="run" :disabled="!lab?.ready" @click="lab?.run(item.id)">
            <svg width="16" height="16" viewBox="0 0 16 16" aria-hidden="true"><path d="M4 2.5 13 8l-9 5.5Z" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round" /></svg>
          </button>
        </div>
      </section>
    </div>
  </div>
</template>

<style>
.cppos-landing .VPDoc > .container,
.cppos-landing .VPDoc > .container > .content,
.cppos-landing .VPDoc .content-container { max-width: 1104px !important; min-width: 0; margin-inline: auto; }
.cppos-landing .VPDoc > .container > .content { padding-inline: 24px; }
.cppos-landing .vp-doc > div > :not(.cppos-home) { max-width: 860px; margin-inline: auto; }
.cppos-landing .card-contributors-meta { display: none; }
@media (max-width: 480px) { .cppos-landing .VPNavBar .font-size-switcher { display: none; } }
@media (max-width: 360px) { .cppos-landing .VPNavBar .bm-toggle__label { display: none; } }
@media (max-width: 768px) { .cppos-landing .VPDoc > .container > .content { padding: 0; } }
</style>

<style scoped>
.cppos-home { margin: 0 auto 48px; color: var(--vp-c-text-1); font-size: 14px; }
.weekly-masthead { justify-content: flex-start; padding-bottom: 18px; border-bottom: 1px solid var(--vp-c-divider); }
.weekly-masthead__brand { margin-right: auto; font: bold 19px var(--vp-font-family-mono); }
.cover { display: grid; grid-template-columns: .95fr 1.05fr; gap: 5%; align-items: center; margin: 52px 0 62px; }
.intro .kicker, h1 span, small { color: var(--weekly-amber); }
.intro .kicker { font-size: 13px; font-weight: 600; }
.intro h1 { margin: 17px 0 20px; font-size: clamp(37px, 4.1vw, 55px); line-height: 1.21; letter-spacing: -.05em; font-weight: 800; }
.intro p, section p { color: var(--vp-c-text-2); line-height: 1.85; }
.intro p { font-size: 16px; max-width: 26em; }
.intro code { color: var(--weekly-amber); }
.actions { display: flex; flex-wrap: wrap; align-items: center; gap: 20px; margin-top: 28px; }
.cppos-home a:not(.weekly-primary) { text-decoration: none; color: inherit; }
.cppos-home a:not(.weekly-primary):hover, .actions a:last-child { color: var(--vp-c-brand-1); }
.weekly-section-heading { scroll-margin-top: 88px; }
.weekly-section-heading h2 { margin: 0; padding: 0; border: 0; font-size: 17px; font-weight: 700; }
.prep, .station, .station a { display: flex; align-items: center; }
.prep, .station a { gap: 16px; }
.prep { padding: 15px 24px; border-radius: 12px; background: var(--weekly-amber-soft); }
.prep span { margin-left: auto; font-size: 12px; white-space: nowrap; color: var(--vp-c-text-2); }
small { font: 13px var(--vp-font-family-mono); }
.stages { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 18px; margin-top: 18px; align-items: start; }
.stages section { border: 1px solid var(--vp-c-border); border-radius: 14px; padding: 22px 24px 8px; background: var(--vp-c-bg-elv); }
.stages h3 { margin: 0; font-weight: 700; font-size: 20px; }
.stages p { margin: 7px 0 16px; font-size: 13px; }
.station { border-top: 1px solid var(--vp-c-divider); }
.station a { flex: 1; padding-block: 13px; }
.station button { display: grid; place-items: center; width: 40px; height: 40px; border-radius: 50%; color: var(--vp-c-text-2); }
.station button:hover { background: var(--vp-c-brand-soft); color: var(--vp-c-brand-1); }
.station button:disabled { opacity: .4; cursor: not-allowed; }
@media (max-width: 860px) {
  .cover, .stages { grid-template-columns: 1fr; gap: 22px; }
  .cover { margin: 22px 0 40px; }
  .intro p { max-width: none; margin: 0; font-size: 15px; }
  .actions { margin-top: 18px; }
  .weekly-masthead__brand span, .prep span { display: none; }
  .prep, .stages section { padding-inline: 16px; }
  .weekly-masthead, .actions { font-size: 13px; gap: 12px; }
  .intro h1 { font-size: clamp(30px, 8.7vw, 46px); margin: 10px 0 12px; }
}
</style>
