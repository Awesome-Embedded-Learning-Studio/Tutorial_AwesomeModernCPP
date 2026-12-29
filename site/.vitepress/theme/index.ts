import DefaultTheme from 'vitepress/theme'
import { defineAsyncComponent, h } from 'vue'
import type { Theme } from 'vitepress'
import ReadingProgress from './components/ReadingProgress.vue'
import ScreenshotCarousel from './components/ScreenshotCarousel.vue'
import ChapterNav from './components/ChapterNav.vue'
import ChapterLink from './components/ChapterLink.vue'
import TalkInfoCard from './components/TalkInfoCard.vue'
import RefLink from './components/RefLink.vue'
import ReferenceCard from './components/ReferenceCard.vue'
import ReferenceItem from './components/ReferenceItem.vue'
import OnlineCompilerDemo from './components/OnlineCompilerDemo.vue'
import QuizProblem from './components/QuizProblem.vue'
import QuizSolutions from './components/QuizSolutions.vue'
import QuizHome from './components/QuizHome.vue'
import WeeklyHomeWidget from './components/WeeklyHomeWidget.vue'
import WeeklyPageHeader from './components/WeeklyPageHeader.vue'
import WeeklyPracticeProvider from './components/WeeklyPracticeProvider.vue'
import HomeHeroVisual from './components/HomeHeroVisual.vue'
import ProofStrip from './components/ProofStrip.vue'
import HomePathExplorer from './components/HomePathExplorer.vue'
import FontSizeSwitcher from './components/FontSizeSwitcher.vue'
import ThemeSwitcher from './components/ThemeSwitcher.vue'
import ResizableSidebar from './components/ResizableSidebar.vue'
import { setupThemeRuntime } from './theme-runtime'
import { subscribeAfterRouteChange } from './router-hooks'
import { setupMermaid } from './mermaid-client'
import { setupTerminal } from './terminal-client'
import MermaidLightbox from './components/MermaidLightbox.vue'
import { setupDocImageZoom } from './image-client'
import ImageLightbox from './components/ImageLightbox.vue'
import NavSpinner from './components/NavSpinner.vue'
import QQGroupCard from './components/QQGroupCard.vue'
import Anim from './components/Anim.vue'
import TagExplorer from './components/TagExplorer.vue'
import DocTags from './components/DocTags.vue'
import StatusToast from './components/StatusToast.vue'
import BookmarkButton from './components/BookmarkButton.vue'
import BookmarkList from './components/BookmarkList.vue'
import NoteCapture from './components/NoteCapture.vue'
import ArticleNotes from './components/ArticleNotes.vue'
import { setupBookmarkRestore, setupBookmarkAutoTrack } from './composables/useBookmarks'
import ArticleContributors from './components/ArticleContributors.vue'
import CommunityExplorer from './components/CommunityExplorer.vue'
import RoadmapJourney from './components/RoadmapJourney.vue'
import VolumeCardGrid from './components/VolumeCardGrid.vue'
import PathChooser from './components/PathChooser.vue'
import HomeIssueBoard from './components/HomeIssueBoard.vue'
import MaturityBoard from './components/MaturityBoard.vue'
import ConcurrencyTimeline from './components/ConcurrencyTimeline.vue'
import { IssueBoard } from '@aels/loupe-ui'
import { setupDevFakeLag } from './dev-fake-lag'
import { withBase } from 'vitepress'
import { AsmExecutorPlugin } from './vendor/asm-playground/index.js'
import './generated/tamcpp-tokens.css'
import './vendor/asm-playground/asm-playground.css'
import './custom.css'
import './article-code.css'
import './article-quote.css'
import './article-table.css'
import './article-list.css'
import './weekly.css'
import './tags.css'
import './roadmap.css'
import './article-contributors.css'

export default {
  extends: DefaultTheme,
  Layout() {
    return h(WeeklyPracticeProvider, null, { default: () => h(DefaultTheme.Layout, null, {
      'layout-top': () => [h(NavSpinner), h(ReadingProgress), h(ResizableSidebar), h(MermaidLightbox), h(ImageLightbox), h(StatusToast), h(NoteCapture)],
      'doc-before': () => [h(WeeklyPageHeader), h(ArticleContributors, { variant: 'meta' })],
      'doc-footer-before': () => [h(ArticleContributors, { automatic: true }), h(DocTags)],
      'aside-outline-after': () => h(ArticleNotes),
      'home-hero-image': () => h(HomeHeroVisual),
      'home-hero-actions-after': () => h('div', { class: 'proof-on-mobile' }, [h(WeeklyHomeWidget), h(ProofStrip)]),
      'home-hero-after': () => [h(WeeklyHomeWidget), h('div', { class: 'proof-on-desktop' }, [h(ProofStrip)])],
      'home-features-before': () =>
        h('div', { class: 'home-pre-features' }, [h(ScreenshotCarousel)]),
      'home-features-after': () => [h(HomePathExplorer), h(HomeIssueBoard)],
      'nav-bar-content-after': () => [h(ThemeSwitcher), h(FontSizeSwitcher), h(BookmarkButton)],
      'nav-screen-content-after': () => [h(ThemeSwitcher), h(FontSizeSwitcher), h(BookmarkButton)],
    }) })
  },
  setup() {
    setupThemeRuntime(subscribeAfterRouteChange)
    setupMermaid()
    setupTerminal()
    setupDocImageZoom()
    setupDevFakeLag()
    setupBookmarkRestore()
    setupBookmarkAutoTrack()
  },
  enhanceApp({ app }) {
    app.component('ChapterNav', ChapterNav)
    app.component('ChapterLink', ChapterLink)
    app.component('TalkInfoCard', TalkInfoCard)
    app.component('RefLink', RefLink)
    app.component('ReferenceCard', ReferenceCard)
    app.component('ReferenceItem', ReferenceItem)
    app.component('OnlineCompilerDemo', OnlineCompilerDemo)
    app.component('QuizProblem', QuizProblem)
    app.component('QuizSolutions', QuizSolutions)
    app.component('QuizHome', QuizHome)
    app.component('QQGroupCard', QQGroupCard)
    app.component('TagExplorer', TagExplorer)
    app.component('ArticleContributors', ArticleContributors)
    app.component('CommunityExplorer', CommunityExplorer)
    app.component('RoadmapJourney', RoadmapJourney)
    app.component('VolumeCardGrid', VolumeCardGrid)
    app.component('PathChooser', PathChooser)
    app.component('MaturityBoard', MaturityBoard)
    app.component('ConcurrencyTimeline', ConcurrencyTimeline)
    app.component('IssueBoard', IssueBoard)
    app.component('Anim', Anim)
    app.component('StructureTrace', defineAsyncComponent(() => import('./components/StructureTrace.vue')))
    app.component('LoggingLab', defineAsyncComponent(() => import('./components/LoggingLab.vue')))
    app.component('CpposHome', defineAsyncComponent(() => import('./components/CpposHome.vue')))
    app.component('CpposBootWalk', defineAsyncComponent(() => import('./components/CpposBootWalk.vue')))
    app.component('CpposPageWalk', defineAsyncComponent(() => import('./components/CpposPageWalk.vue')))
    app.component('CpposTrapWalk', defineAsyncComponent(() => import('./components/CpposTrapWalk.vue')))
    app.component('CpposTaskWalk', defineAsyncComponent(() => import('./components/CpposTaskWalk.vue')))
    app.component('CppTuiScope', defineAsyncComponent(() => import('./components/cpptui/Scope.vue')))
    app.component('CppTuiTerminal', defineAsyncComponent(() => import('./components/cpptui/Terminal.vue')))
    app.component('CppTuiText', defineAsyncComponent(() => import('./components/cpptui/TextGrid.vue')))
    app.component('CppTuiCanvas', defineAsyncComponent(() => import('./components/cpptui/CanvasDiff.vue')))
    app.component('CppTuiLoop', defineAsyncComponent(() => import('./components/cpptui/EventLoop.vue')))
    app.component('CppTuiCapture', defineAsyncComponent(() => import('./components/cpptui/Capture.vue')))
    app.component('CppTuiLayout', defineAsyncComponent(() => import('./components/cpptui/Layout.vue')))
    app.component('CppTuiWindows', defineAsyncComponent(() => import('./components/CppTuiWindows.vue')))
    app.component('CppTuiMonitor', defineAsyncComponent(() => import('./components/CppTuiMonitor.vue')))
    app.component('BookmarkList', BookmarkList)
    app.use(AsmExecutorPlugin, { workerUrl: withBase('/asm-engine/executor-worker.js') })
  }
} satisfies Theme
