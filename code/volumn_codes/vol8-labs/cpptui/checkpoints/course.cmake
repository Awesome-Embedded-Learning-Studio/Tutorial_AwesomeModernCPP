# Number, short name, goal, edit location, expected failing test, optional demo assertion,
# then one intervention, a visible result, and a question to try after the repair.
chapter(01 status "把可见通道数放在斜线左边"
    user/lesson/main.cpp status lesson.run "通道  3/4.*通道  1/2"
    "状态行把总数和可见数写反了。保留两次调用，只改格式化参数的次序。"
    "两行分别显示 `通道  3/4`、`通道  1/2`。"
    "让第一个参数变成 0，斜线右边应该变吗？")

chapter(02 width "按字素累加列宽"
    base/src/text.cpp TextWidth text.glyphs "A中B"
    "`size()` 数的是字节。循环调用已有的 `NextGlyph`，让它推进剩余文本，累加每个字素的列宽。累加前检查 int 上限。"
    "`A中B` 占 5 字节、4 列。字母 e 加组合重音占 3 字节、1 列。"
    "把组合重音放到整段文字开头。文字测试为什么期望一个替换字符？")

chapter(03 canvas "覆盖续格时擦掉整个宽字"
    base/src/canvas.cpp Canvas::erase_glyph canvas.rendering "覆盖前：时钟"
    "改写“时”的右半格后，左边仍留着旧字。遇到列宽为 0 的续格时，找到它的首格，再交给下方已有的双格清理逻辑。"
    "覆盖后得到 ` A钟`，A 左边恰好一个空格，总宽仍是四列。"
    "把 A 换成一个汉字，让它横跨两个旧字。画布该擦掉几格？")

chapter(04 delta "跳过两帧之间没变的格子"
    base/src/renderer.cpp Renderer::render canvas.rendering "改一格"
    "相同画面也在反复发送。保留对续格的处理，只有在不需要整屏重画时才比较上一帧的同一位置。"
    "第二帧输出 0 字节，改一格后又有输出。"
    "只改颜色，不改文字。比较对象是字符串，还是整个 Cell？")

chapter(05 icon "把上下两个像素画进一格"
    libs/ui/src/icon.cpp Icon::draw canvas.rendering "采样中"
    "芯片图标缺了一半细节。上下两次取位不该读同一行。画布坐标每前进一行，像素数组前进两行。"
    "测试里的三格依次是 `▀▄█`。演示里的芯片由八行像素压成四行终端格。"
    "把任意一个输入位从 0 改成 1，猜猜终端里的哪半格会亮。")

chapter(06 characters "等齐一个码点再交给输入框"
    libs/terminal/src/characters.cpp Utf8Input::push lesson.run "UTF-8：中"
    "续字节一到就被丢弃。将有效位并入已有值，减少还需要的字节数。完整且满足最短编码限制时，调用 character。"
    "依次送入 E4、B8、AD。前两次提示等待，第三次出现“中”。下方还会显示 UTF-16 的代理对结果。"
    "在半个汉字后插入 ASCII，再补齐旧字节。哪一次输入应该被保留？")

chapter(07 pointer "把鼠标坐标换算到画布原点"
    libs/terminal/src/decoder.cpp decode_mouse terminal.decoder "列和行从 0 开始"
    "SGR 报告里的第一格是 (1, 1)，画布左上角是 (0, 0)。只在坐标解析和合法性检查通过后换算一次。"
    "按下位置是 `17,23`，拖动和松开位置都是 `20,24`。"
    "把同一份报告分成两次输入，事件应该在哪一次出现？")

chapter(08 session "分清等待超时和输入结束"
    user/lesson/main.cpp keep_running lesson.run "Tick：继续.*回车：继续.*Ctrl.C：退出.*输入结束：退出"
    "事件为空或收到退出键才结束。普通按键、文字和 Tick 都要继续。两个平台的终端适配已提供，这一关只改调用者。"
    "四行依次给出继续、继续、退出、退出。去掉 `--plain` 后，静置一秒仍能继续输入，按 Ctrl+C 回到原终端。"
    "对照 `Terminal::open` 和会话析构函数，看看失败时由谁还原终端。")

chapter(09 loop "让预览尺寸和命令行参数一致"
    libs/app/src/app.cpp Driver::Driver lesson.run "画布  32 列 3 行"
    "预览时行列颠倒，短的一边放不下标题。修正 `--plain 列数 行数` 的参数映射，沿用已有的 dimension 校验。"
    "用 `--plain 32 3` 看到 32 列、3 行，换成 `--plain 40 5` 就得到 40 列、5 行。交互运行时敲回车能计数。"
    "把宽度改成 0。预览参数错误时，程序应不应该接管终端？")

chapter(10 capture "按 Esc 恢复拖动前的分隔线"
    libs/ui/src/splitter.cpp Splitter::cancel lesson.run "Esc 恢复：12"
    "分隔线被拖出右边界后，取消操作只结束捕获，没有还原位置。在起点仍有效时恢复用户偏好的列号，再清除起点。"
    "回放依次打印 12、16、18、12，下面的时钟波形回到原位置。"
    "把取消换成松开鼠标，最后一列应该是多少？")

chapter(11 scope "让空格只切换当前通道"
    user/scope/scope.cpp Scope::handle scope.interaction ""
    "方向键选中了 MOSI，按空格却关不掉它。找到处理 kToggle 的分支，只改变焦点所在通道的开关。"
    "运行 TinyScope，按下方向键 ↓、空格、↑。焦点回到 SCK，MOSI 仍显示关闭。按 T 换色，Q 退出。"
    "在分隔线上按住并拖动，按 Esc。上一关的撤销逻辑在此处由谁调用？")

chapter(12 painter "按可用列数居中站牌"
    libs/ui/src/painter.cpp Painter::centered lesson.run "│    候车室    │"
    "标题现在靠在左边。用局部宽度减去 TextWidth 的结果，把余量均分给两边。长标题从局部第 0 列开始裁剪。"
    "候车室两边各有四个空格。第二行只显示“开往海边的列车”，右侧的发车时间还在。"
    "长标题为什么不能沿用负数起点？分别观察标题开头和旁边的站台号。")

chapter(13 layout "让正文拿到两份剩余宽度"
    libs/ui/src/box.cpp Box::reflow lesson.run "正文 24 列"
    "50 列扣掉两道间隔，三栏按 1:2:1 分。用本栏权重和剩余总权重分配 extra，保留已有的余量更新。"
    "目录 12 列，正文 24 列，批注 12 列。三栏加两道间隔刚好 50 列。"
    "改成 51 列，多出来的一列归谁？")

chapter(14 controls "分别处理滑块的松手和撤销"
    libs/ui/src/controls.cpp Slider::input lesson.run "按 Esc 恢复到 70"
    "第一次拖动松手确认了音量。第二次拖动按 Esc 时，有起点就恢复原值并结束捕获，没有起点就把按键留给外层。"
    "音量从 20 经 50 到 70，下一次拖到 90 后按 Esc，结果仍是 70。"
    "窗口也用 Esc 关闭。哪一次 Esc 应该由滑块消费？")

chapter(15 counter "让焦点能反向绕回末尾"
    libs/ui/src/desktop.cpp Desktop::traverse ui.desktop ""
    "Tab 正常，Shift+Tab 却原地不动。用可聚焦控件的数量求反向步长，不直接对无符号下标做减一。"
    "TinyCounter 里按回车加一，按 Shift+Tab 再按回车清零。测试还会检查禁用项与空布局。本关只接键盘。"
    "两个按钮看不出正反方向的差别，为什么测试用了三个选项？")

chapter(16 modal "别让确认框外的点击传到底层"
    libs/ui/src/desktop.cpp Desktop::layer_at ui.desktop "画布设置"
    "打开确认框后点外面的“切换主题”，下层竟然收到点击。按从前到后的顺序查找窗口，遇到模态窗口就停止向下查找。"
    "点“恢复默认主题”，再点窗外的“切换主题”，界面保持不变。按 Esc 关掉确认框，设置窗口仍能移动和缩放。"
    "普通浮窗和模态窗口的边框看起来相近，什么条件决定能否点到背后？")

chapter(17 editor "用字素边界替换中英文选区"
    libs/ui/src/text_field.cpp TextField::replace_selection ui.text_field "海风路"
    "拖选后输入只会插入，旧字还在。把选区两端按大小排序，从 slots_ 里取出对应的字节起止位置。"
    "把“海风路”里的“风”拖选后换成“滨”，站牌变成“海滨路”。反向拖选和退格也要生效。输入 q 不退出，Ctrl+C 退出。"
    "拿字素下标直接当 UTF-8 字节偏移，会怎样影响前面已有汉字的选区？")

chapter(18 table "让键盘选中的车次留在视野内"
    libs/ui/src/table.cpp Table::reveal ui.controls "G101"
    "按 End 选中了末班车，画面却停在顶部。根据容量和当前下标计算首行允许的范围，限制在 0 和 last_top() 之间，尽量少滚动。"
    "在 80 列、24 行的终端按 End 看到 G136，Home 回到 G101。转动滚轮可以只看别处，不修改选中的车次。"
    "把窗口缩到只够显示表头，再放大。哪一行仍应被选中？")

chapter(19 spinner "只在收到时钟事件时推进动画"
    libs/ui/src/graphics.cpp Spinner::tick ui.graphics "列车正在进站"
    "列车下方的等待符号停住了。运行中每次 Tick 只推进一帧，到末尾回到开头。不要在 paint 里等待或更改状态。"
    "直接运行 lesson，等待符号会转动。`--plain` 只输出一帧。按 Q 退出。"
    "把示例的时钟间隔加倍，哪些内容会变化，哪些内容保持不动？")

chapter(20 board "配置完成时保留正在编辑的焦点"
    user/board/board.cpp BoardStudio::advance board.interaction ""
    "应用配置时用户已经去改项目名，完成回调却抢走了光标。只有焦点仍在原来的生成按钮上，才转到查看记录。"
    "在 TinyBoard 按 Enter、Tab、Enter。进度未满时点进项目名，完成后输入 q 应写入文本框。记录中保留的是确认时的配置。"
    "再跑一次，期间不碰其他控件。完成后直接按 Enter 能打开记录吗？")

chapter(21 dots "把同一格里的八个点合并起来"
    libs/plot/src/plot.cpp Braille::pixel plot.drawing "七个采样点"
    "折线里有断点，因为新写入的点抹掉了同格旧点。根据局部行列取出点阵掩码，让已亮的位保持点亮。"
    "七个采样点画成一条折线。绘图测试把左列四个点写成 `⡇`，加上右列四个点应得到 `⣿`。"
    "同一个点画两次会不会熄灭？想想按位或和按位异或的区别。")

chapter(22 history "让时间窗包含两端的样本"
    user/monitor/telemetry.cpp Probe::recent lesson.run "最近 1 秒  11 个样本"
    "将采样间隔数当成了样本数。保留时长限幅，计算最后一段连续样本的数量，别漏掉左端点。"
    "10 Hz 下，最近 1 秒应当有 11 个样本。输出还会显示推进一个时刻前后的电流。"
    "取最近 0 秒，该返回空序列还是最新的一个点？")

chapter(23 chart "让统计值和折线使用同一时间窗"
    user/monitor/chart.cpp Chart::draw chart.window "负载电流"
    "标题写最近 4 秒，绘图却借用了全部历史。用当前图的秒数取得样本，让折线和统计值读取同一段数据。"
    "演示画出 4 秒曲线。测试另用一组已知样本：1 秒内最低 200、均值 218、峰值 400 mA。更早的 900 mA 不应出现。"
    "若只改坐标轴标签而不改采样范围，用户会误读哪一个峰值？")

chapter(24 monitor "暂停采样时也停掉定时唤醒"
    user/monitor/monitor.cpp Monitor::interval monitor.interaction ""
    "暂停后曲线不动，事件循环却还在定时醒来。按 paused_ 的状态返回零间隔或正常采样周期，保留键盘输入和鼠标响应。"
    "运行 TinyMonitor，按空格暂停，方向键仍能切换通道和时间窗。采样编号不动，回车后继续变化。"
    "对照第 08 关，停止定时唤醒为什么没有结束程序？试试把窗口缩到 30 列、8 行。")
