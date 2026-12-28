<script setup lang="ts">
import { ref } from 'vue'
import { withBase } from 'vitepress'
import CpposLab from './CpposLab.vue'
import images from './cppos.json'

const lab = ref<InstanceType<typeof CpposLab>>()
const chapter = (id: string) => withBase(`/vol8-domains/operating-system/cppos/${id}/`)
const stages = [
  { start: 1, title: '从开机到虚拟内存', question: '内核的第一行字是怎么打印出来的？' },
  { start: 4, title: '让用户程序跑起来', question: '程序怎么请内核帮它输出一句话？' },
  { start: 7, title: '进程与调度', question: '一个程序忙个不停，别的程序还有机会运行吗？' },
  { start: 10, title: '文件、Shell 与隔离', question: '敲下 hello 之后，谁去找这个程序？' },
]
</script>

<template>
  <div class="cppos-home vp-raw">
    <nav class="weekly-masthead" aria-label="cppos 导航">
      <span class="weekly-masthead__brand">cppos <span>/ OPERATING SYSTEMS</span></span>
      <a href="#课程目录">课程目录</a>
      <a href="#动手之前要备好的工具">本地搭建</a>
    </nav>
    <header class="cover">
      <div class="intro">
        <p class="kicker">第八卷 · 操作系统实战</p>
        <h1>用 C++ 写一个<br><span>小小的操作系统。</span></h1>
        <div class="actions">
          <a class="weekly-primary" :href="chapter('ch01-boot')">从第 1 站开始 <span>→</span></a>
          <a :href="chapter('ch00-prerequisites')">先补补 RISC-V ↗</a>
        </div>
      </div>
      <CpposLab ref="lab" />
    </header>
    <div id="课程目录" class="weekly-section-heading">
      <h2>课程目录 <span class="weekly-mono">/ COURSE MAP</span></h2>
      <span>点标题读教程，点 ▷ 运行这一站的内核</span>
    </div>
    <a class="prep" :href="chapter('ch00-prerequisites')">
      <small>00</small><strong>先把 RISC-V 和这台虚拟机认一遍</strong><span>预备知识</span> ↗
    </a>
    <div class="stages">
      <section v-for="(stage, i) in stages" :key="stage.start">
        <h3>{{ stage.title }}</h3>
        <p>{{ stage.question }}</p>
        <div v-for="item in images.presets.slice(stage.start - 1, (stages[i + 1]?.start ?? images.presets.length + 1) - 1)"
          :key="item.id" class="station">
          <a :href="chapter(item.id)"><small>{{ item.id.slice(2, 4) }}</small>{{ item.label.split('：')[1] }}</a>
          <button :title="`运行${item.label}`" :aria-label="`运行${item.label}`" :disabled="!lab?.ready" @click="lab?.run(item.id)">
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
