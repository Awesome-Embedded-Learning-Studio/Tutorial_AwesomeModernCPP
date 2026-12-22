type Cell = { id: string, text: string, focus: boolean }
type Row = { label: string, cells: Cell[], indexed: boolean, meter?: number }
type Step = { action: string, note: string, rows: Row[] }
export type Scene = { title: string, steps: Step[] }

// Each space-separated token is one slot. * marks the current operation,
// _ reserves an empty slot. A shared group lets values travel between rows.
// An optional #suffix distinguishes equal values that exchange positions.
function row(label: string, slots: string, indexed = true, group = label): Row {
  const counts = new Map<string, number>()
  const cells = slots.split(' ').map(
    (token, i) => {
      const focus = token.startsWith('*')
      const value = focus ? token.slice(1) : token
      const text = value === '_' ? '' : value.split('#')[0]
      const ordinal = counts.get(value) ?? 0
      counts.set(value, ordinal + 1)
      const id = text ? `${group}:${value}:${ordinal}` : `${label}:empty:${i}`
      return { id, text, focus }
    }
  )
  return { label, cells, indexed }
}
function bar(label: string, value: number, max: number): Row {
  return { label: `${label}　${value}`, cells: [], indexed: false, meter: 100 * value / max }
}
function step(action: string, note: string, ...rows: Row[]): Step { return { action, note, rows } }
function scene(title: string, ...steps: Step[]): Scene { return { title, steps } }
function mark(values: (number | string)[], ...selected: number[]) {
  return values.map((v, i) => selected.includes(i) ? `*${v}` : v).join(' ')
}
const chain = (slots: string) => row('从头到尾 →', slots, false)
const ring = (h: number, t: number, slots: string, note: string) =>
  step(`head = ${h}　tail = ${t}`, note, row('物理位置 · 留一格区分空和满', slots))
const heap = (action: string, slots: string, note: string) => step(action, note, row('最大堆 · 数组下标从 0 开始', slots))
const pair = (keys: string, values: string) => [row('键', keys), row('值', values)]
const cuckoo = (action: string, a: string, b: string, note: string) =>
  step(action, note, row('表一', a, true, 'table'), row('表二', b, true, 'table'))

export const buildList = scene(
  '从链尾开始建链',
  step('Node* head = nullptr;', '现在是空链。咱们从链尾开始，先创建装着 30 的节点。'),
  step('Node* c = new Node{30, nullptr};', 'c 指向刚创建的节点。它在链尾，next 里存的是 nullptr。'),
  step('Node* b = new Node{20, c};', '把 c 存的地址写进新节点的 next。现在从 20 就能找到 30。'),
  step('Node* a = new Node{10, b};', '新节点的 next 指向装着 20 的节点。三个节点已经串好了，可 head 还是空的。'),
  step('head = a;', '把 a 存的地址复制给 head。现在从 head 出发，就能依次读到 10、20 和 30。')
)

export const traces = {
  growth: scene(
    '容量从 2 增到 4',
    step(
      'size = 2　capacity = 2',
      '旧数组已经装满，再追加 30 需要更大的空间。',
      row('旧数组', '10 20', true, 'storage'),
      row('准备申请的空间', '_ _ _ _')
    ),
    step(
      '申请 4 格，复制两个元素',
      '先把 10 和 20 复制到新数组，旧数组还在。',
      row('旧数组', '10 20', true, 'storage'),
      row('新数组', '*10 *20 _ _')
    ),
    step(
      'size = 3　capacity = 4',
      '释放旧数组，在新数组的下标 2 写入 30。末尾还空着一格。',
      row('旧数组已释放', '已释放', false),
      row('新数组', '10 20 *30 _')
    )
  ),
  next: scene(
    '沿 next 遍历链表',
    step('Node* p = head;', '用另一个指针 p 来走这条链。起初它和 head 指向同一个节点，读到的值是 10。'),
    step('p = p->next;', '把 10 的 next 里存的地址交给 p。顺着箭头看，这正是 20 所在的地址。'),
    step('p = p->next;', '再读一次 next，p 就指向了 30。咱们从头走了两步，head 还指着 10。'),
    step('p = p->next;', '从链尾读到 nullptr，遍历结束。现在 p 为空，不能再读它指向的节点了。')
  ),
  front: scene(
    '把 99 插到链表头部',
    step('head → 10', '原有的三个节点依次相连。', chain('_ 10 20 30'), row('新节点的 next', '空', false)),
    step(
      '99.next → 10',
      '让新节点记住原来的表头。此时从 head 出发还看不到 99。',
      chain('_ 10 20 30'),
      row('新节点的 next', '*10', false)
    ),
    step('head → 99', '更新 head，原有三个节点的 next 都没变。', chain('*99 10 20 30'), row('新节点的 next', '10', false))
  ),
  access: scene(
    '取下标 3 的元素',
    ...[0, 1, 2, 3].map(
      i => step(
        `从表头走了 ${i} 步`,
        i === 3 ? '链表也找到了 40。下标从 0 数起，一共跟了三次指针。' : `数组可以直接算出 40 的地址。链表从头往后走，现在读到 ${(i + 1) * 10}。`,
        row('数组 · 按下标访问', '10 20 30 *40'),
        chain(mark([10, 20, 30, 40], i))
      )
    )
  ),
  splice: scene(
    '把节点 11 到 13 接到 a 尾部',
    ...[
      ['0 1 2 _ _ _', '10 11 12 13 14', '两条链各自相连。下面按遍历顺序画，格子不代表内存地址。'],
      ['0 1 *2 _ _ _', '10 *11 *12 *13 14', '选中从 11 开始、到 14 之前的三个节点。它们之间的顺序不变。'],
      ['0 1 2 *11 *12 *13', '10 14 _ _ _', '10 现在接到 14。沿 a 从 2 继续走会看到 11、12、13，节点地址没变。']
    ].map(
      ([a, b, n], i) => step(
        ['剪接前', '选取 [11, 14) 对应的节点', '剪接后'][i],
        n,
        row('链表 a →', a, false, 'list'),
        row('链表 b →', b, false, 'list')
      )
    )
  ),
  ends: scene(
    '同样放入 A、B、C，谁先出来？',
    ...[
      ['A _ _', 'A _ _', '先放入 A。'],
      ['A B _', 'A B _', '再放入 B。'],
      ['A B *C', '*A B C', '放入 C。栈顶是 C，队头仍是 A。'],
      ['A B _', 'B C _', '栈弹出 C，队列取出 A。这里用数组模拟队列，B 和 C 都往左移一格。']
    ].map(
      ([a, b, n], i) => step(['放入 A', '放入 B', '放入 C', '各取出一个'][i], n, row('栈 · 右端是栈顶', a), row('队列 · 左端是队头', b))
    )
  ),
  ring: scene(
    '写到末尾后，下一个数放哪？',
    ring(0, 6, '1 2 3 4 5 6 _ _', '先写入 1 到 6。tail 指向下一次要写的位置。'),
    ring(2, 6, '_ _ *3 4 5 6 _ _', '取出 1 和 2，队头移到下标 2。'),
    ring(2, 7, '_ _ 3 4 5 6 *7 _', '把 7 写在下标 6，下一格是数组末尾。'),
    ring(2, 0, '_ _ 3 4 5 6 7 *8', '写入 8 后，(7 + 1) % 8 等于 0。'),
    ring(2, 1, '*9 _ 3 4 5 6 7 8', '9 写回下标 0。再推进 tail 就会遇到 head，所以队列已满。')
  ),
  blocks: scene(
    '定位 d[421]',
    step(
      '每块 128 格',
      '假设首元素在第一块的开头。先把 421 分成整块和块内偏移。',
      row('各块的起始下标', '0 128 256 384 512'),
      row('目标所在块', '_ _ _ _ _', false)
    ),
    step(
      '421 ÷ 128 = 3 余 37',
      '跳过三个完整块，在块表下标 3 取得地址。',
      row('各块的起始下标', '0 128 256 *384 512'),
      row('块内偏移 35 到 39 对应的下标', '419 420 421 422 423', false)
    ),
    step(
      '384 + 37 = 421',
      '从这块的开头数到偏移 37，就找到了目标。',
      row('各块的起始下标', '0 128 256 *384 512'),
      row('块内偏移 35 到 39 对应的下标', '419 420 *421 422 423', false)
    )
  ),
  modulo: scene(
    '同一批数，换个模数',
    ...[0, 1, 2, 3].map(
      i => step(
        `插入 ${i * 100}`,
        `只画已经插入的键对应的桶号。对 100 取模都得到 0，对 101 取模这次得到 ${i * 100 % 101}。`,
        ...[100, 101].map(m => row(`对 ${m} 取模`, mark([0, 1, 2, 3].map(j => j <= i ? j * 100 % m : '_'), i), false))
      )
    )
  ),
  rehash: scene(
    '换桶后，键 99 在哪？',
    step(
      '99 % 13 = 8',
      '用整数本身作哈希值。42 和 99 原来分别挂在桶 3 和桶 8。',
      row('节点的键', '42 99', false),
      row('桶号 · 共 13 个桶', '3 *8', false)
    ),
    step(
      '42 % 29 = 13',
      '改用 29 个桶，先算出 42 的新桶号。下面只列已经算好的结果。',
      row('节点的键', '*42 99', false),
      row('桶号 · 共 29 个桶', '*13 _', false)
    ),
    step(
      '99 % 29 = 12',
      '99 从桶 8 换到桶 12。链地址表只要改链接，不必复制节点。',
      row('节点的键', '42 *99', false),
      row('桶号 · 共 29 个桶', '13 *12', false)
    )
  ),
  bst: scene(
    '在搜索树里找 60',
    ...['60 大于根节点 50，去右子树。', '60 小于 70，走向它的左孩子。', '读到 60。路径只经过三层，没有访问 30 的子树。'].map(
      (note, i) => step(
        ['60 > 50', '60 < 70', '60 = 60'][i],
        note,
        row('根', i === 0 ? '*50' : '50', false),
        row('第二层', i === 1 ? '30 *70' : '30 70', false),
        row('第三层', i === 2 ? '20 40 *60 80' : '20 40 60 80', false)
      )
    )
  ),
  heap: scene(
    '沿下标追踪上浮和下沉',
    heap('插入 10', '9 6 4 1 5 3 2 1#leaf *10', '新元素在下标 8，父节点在下标 3。'),
    heap('8 → 3', '9 6 4 *10 5 3 2 1#leaf 1', '10 比 1 大，交换后再和 6 比。'),
    heap('3 → 1', '9 *10 4 6 5 3 2 1#leaf 1', '10 又超过了 6，只剩根节点 9。'),
    heap('1 → 0', '*10 9 4 6 5 3 2 1#leaf 1', '10 成为新的堆顶。'),
    heap('移除 10', '*1 9 4 6 5 3 2 1#leaf _', '用末尾的 1 补到根。两个孩子里 9 较大。'),
    heap('0 → 1', '9 *1 4 6 5 3 2 1#leaf _', '交换后再看 6 和 5，选 6。'),
    heap('1 → 3', '9 6 4 *1 5 3 2 1#leaf _', '剩下的孩子也是 1，不必继续交换。')
  ),
  choose: scene(
    '同一批数，下一步要取谁？',
    ...[
      ['取下标 1', '数组', '8 *2 9 4', '数组按位置找，第二个元素是 2。'],
      ['取最早放入的数', '队列', '*8 2 9 4', '队头保留最先放入的 8。'],
      ['取最近放入的数', '栈', '8 2 9 *4', '栈顶是最后放入的 4。'],
      ['取最大值', '最大堆', '8 2 *9 4', '堆顶给出 9。图中标出它在输入里的位置，并非建堆后的布局。']
    ].map(
      ([job, name, slots, n]) => step(`${job} → ${name}`, n, row('原始输入 · 从左到右', slots))
    )
  ),
  factors: scene(
    '从容量 4 开始追加',
    ...[[4, 4, 4], [5, 8, 6], [7, 8, 9], [9, 16, 9], [10, 16, 13]].map(
      ([n, a, b]) => step(
        `已有 ${n} 个元素`,
        `以 16 格为满刻度，扩容时向下取整。此刻两种方案各空出 ${a - n} 格和 ${b - n} 格。`,
        bar('翻倍后的容量', a, 16),
        bar('按 1.5 倍增长的容量', b, 16)
      )
    )
  ),
  sharing: scene(
    '给同一条链加一个入口',
    step('ab → A', '从 ab 出发，A 的下一格是 B。', chain('_ A B _')),
    step('B.next → C', '让尾节点 B 指向 C，现在从 ab 出发能读到三个字母。', chain('_ A B *C')),
    step('z → Z → A', '新建 Z，让它也指向 A。ab 仍从 A 开始，两个入口共享后面的三个节点。', chain('*Z A B C'))
  ),
  brackets: scene(
    '只读算式中的括号',
    ...[1, 2, 3, 2, 1, 0].map(
      (depth, i) => step(
        `栈深 ${depth}`,
        i < 3 ? `读到左括号，压入第 ${depth} 层。` : `右括号与第 ${depth + 1} 层配对。${depth ? '退回外面一层。' : '栈空了，三对括号全部匹配。'}`,
        row('按原式从左向右读', mark(['(', '(', '(', ')', ')', ')'], i), false),
        row('栈 · 右端弹出', mark([1, 2, 3].map(n => n <= depth ? n : '_'), depth - 1), false)
      )
    )
  ),
  probe: scene(
    '插入和查找走同一条路',
    step('8 % 7 = 1', '沿用七格小表。下标 1 已经存了 1，试下一格。', row('插入 8', '_ *1 _ _ _ _ _')),
    step('写到下标 2', '下标 2 为空，把 8 放在这里。', row('插入 8', '_ 1 *8 _ _ _ _')),
    step('查找也从下标 1 开始', '重新计算 8 的起点，读到 1，还得往后走。', row('查找 8', '_ *1 8 _ _ _ _')),
    step('第二次比较命中', '在下标 2 找到 8。起始位置和最终位置不一定相同。', row('查找 8', '_ 1 *8 _ _ _ _'))
  ),
  height: scene(
    '顺序插入时，树高落在哪？',
    ...[[10, 3.46, 4, 4.84], [100, 6.66, 7, 9.28], [1000, 9.97, 10, 14.03]].map(
      ([n, l, h, u]) => step(
        `顺序插入 1 到 ${n}`,
        `按文中实验读数，${l} ≤ ${h} ≤ ${u}。三条刻度都画到 15 层。`,
        bar('下界', l, 15),
        bar('实验树高', h, 15),
        bar('上界', u, 15)
      )
    )
  ),
  combine: scene(
    '把两条红链并回父节点',
    step(
      'r 表示红，b 表示黑',
      '从实验右子树开始。8 是 6 的红孩子，10 是 9 的红孩子。',
      row('父节点及其红孩子', '6b *8r', false),
      row('下一层的黑节点及其红孩子', '5b 7b 9b *10r', false)
    ),
    step(
      '9 和 10 合成一个节点',
      '下面每一格表示一个多路节点。9 和 10 共用一格。',
      row('父节点及其红孩子', '6b 8r', false),
      row('三个孩子', '5 7 *9,10', false)
    ),
    step(
      '6 和 8 合成一个节点',
      '键 5 小于 6，7 介于 6 和 8 之间，9 和 10 都大于 8。',
      row('一个节点，两个键', '*6,8', false),
      row('三个孩子', '5 7 9,10', false)
    )
  ),
  directions: scene(
    '三个数，两种堆顶',
    step('输入 1、2、3', '这里按层画出数组，第一格是根。', row('逐个插入最小堆', '*1 _ _', false), row('准备建最大堆', '1 2 3', false)),
    step(
      '分别比较父子',
      '最小堆里的 2 不必上浮。最大堆里，根 1 要和较大的孩子 3 交换。',
      row('逐个插入最小堆', '1 *2 _', false),
      row('准备建最大堆', '*1 2 *3', false)
    ),
    step('比较两个根', '最小堆再插入 3，根仍是 1。最大堆完成交换，根是 3。', row('最小堆', '*1 2 3', false), row('最大堆', '*3 2 1', false))
  ),
  stride: scene(
    '跨过一条缓存行',
    ...[0, 1, 15, 16, 32].map(
      i => step(
        `偏移 ${i * 4} 字节`,
        `假设首地址按 64 字节对齐，每个元素 4 字节。下标 ${i} 在第 ${Math.floor(i / 16) + 1} 条缓存行内，行内偏移 ${i * 4 % 64} 字节。`,
        row('每格标出一行的首个下标', mark([0, 16, 32, 48], Math.floor(i / 16)), false),
        bar('行内已到达的位置（字节，含当前元素）', i * 4 % 64 + 4, 64)
      )
    )
  ),
  chains: scene(
    '同样四个键，查找要比几次？',
    ...[0, 1, 2, 3].map(
      i => step(
        `在长链中比较第 ${i + 1} 次`,
        i < 3 ? '查 D。分散时直接在对应桶找到它，集中时还要沿链走。' : '在长链末尾才遇到 D。这里只数键比较，不计计算桶号的时间。',
        row('四个桶 · 每桶一个键', 'A B C *D'),
        row('同一个桶 · 按链上顺序', mark(['A', 'B', 'C', 'D'], i), false)
      )
    )
  ),
  cuckoo: scene(
    '插入 5 时，谁换了位置？',
    cuckoo('待插入 5', '1 _ *3 2', '_ _ _ *4', '5 的两个候选位置分别由 3 和 4 占着。先换出表一的 3。'),
    cuckoo('第一次换位 · 手里是 3', '1 _ *5 2', '_ _ _ 4', '3 的另一个位置是表二下标 3，那里有 4。'),
    cuckoo('第二次换位 · 手里是 4', '1 _ 5 2', '_ _ _ *3', '4 回到表一找下标 0，这里还有 1。'),
    cuckoo('第三次换位 · 手里是 1', '*4 _ 5 2', '_ _ _ 3', '1 的备用位置在表二下标 0，正好为空。'),
    cuckoo('写入空格，结束', '4 _ 5 2', '*1 _ _ 3', '两张表共存了五个键。最后写入空格没有再换出其他键。')
  ),
  compact: scene(
    '从索引格找到条目',
    step(
      '先插入 A，再插入 B',
      '假设 A 从槽 5 开始，B 从槽 1 开始。索引格存的是条目下标。',
      row('索引表', '_ 1 _ _ _ 0 _ _'),
      row('条目表', 'A B')
    ),
    step('查 B → 槽 1', '在槽 1 读到数字 1，接着去条目表。', row('索引表', '_ *1 _ _ _ 0 _ _'), row('条目表', 'A B')),
    step(
      '条目 1 → B',
      '核对键确实是 B。按插入顺序遍历时，条目表中 A 仍排在 B 之前。',
      row('索引表', '_ *1 _ _ _ 0 _ _'),
      row('条目表', 'A *B')
    )
  ),
  comparison: scene(
    '顺序插入一千个键',
    step('树高 · 单位是层', '这组输入下，AVL 比红黑树少七层。', bar('AVL', 10, 17), bar('红黑树', 17, 17)),
    step('旋转次数 · 重新从 0 计到 1000', '两棵树的旋转次数只相差 7 次。', bar('AVL', 990, 1000), bar('红黑树', 983, 1000)),
    step(
      '只看红黑树的修复记录',
      '变色按修复回合统计。一次变色修复可以修改多个节点，不能把两条的长度当成耗时。',
      bar('旋转次数', 983, 1000),
      bar('变色修复回合', 978, 1000)
    )
  ),
  heapify: scene(
    '从最后一个父节点开始建堆',
    heap('n = 7，起点是 2', '1 2 *3 4 5 6 7', '下标 3 到 6 都是叶子。从下标 2 开始，把 3 和较大的孩子 7 交换。'),
    heap('处理下标 1', '1 *2 7 4 5 6 3', '2 的孩子是 4 和 5，选 5。'),
    heap('处理下标 0', '*1 5 7 4 2 6 3', '根的孩子是 5 和 7，让 7 升到根。'),
    heap('继续下沉', '7 5 *1 4 2 6 3', '1 现在落在下标 2，还小于孩子 6。'),
    heap('建堆完成', '7 5 6 4 2 *1 3', '1 到达叶子。三个父节点分别下沉了 1、1、2 层。')
  ),
  page: scene(
    '一页能放几根孩子指针？',
    ...[4, 8, 16].map(
      k => {
        const m = Math.floor((4096 - 16 + k) / (8 + k))
        return step(
          `每个键 ${k} 字节，最多 ${m} 个孩子`,
          `每页 4096 字节，页头占 16 字节。${m} 根指针搭配 ${m - 1} 个键，再多一个孩子就放不下了。`,
          bar('指针占用（字节）', 8 * m, 4096),
          bar('键占用（字节）', k * (m - 1), 4096)
        )
      }
    )
  ),

  sorted: scene(
    '把无序输入变成有序集合',
    step('收集输入', '先把四个数放在数组里。这时还不能按升序二分查找。', row('数组', '7 1 4 1')),
    step('按升序排序', '两个 1 现在相邻。', row('数组', '*1 *1 4 7')),
    step('去掉重复的 1', '保留一个 1。现在可以从中间的 4 开始二分查找。', row('数组', '1 *4 7'))
  ),
  lookup: scene(
    '查找键 6：树与数组',
    ...[4, 6, 5].map(
      (v, i) => step(
        ['从 4 开始', '缩到右半边', '确定左边界'][i],
        [
          '树根和数组中点都是 4，目标更大。',
          '树在右孩子处找到 6。数组用 lower_bound，还要检查更左边有没有不小于 6 的键。',
          '5 小于目标，边界就在下标 5。核对该处的键是 6。'
        ][i],
        row('搜索树 · 已访问的路径', i === 0 ? '*4 _' : '4 *6', false),
        row('有序数组 · 当前比较位置', mark([1, 2, 3, 4, 5, 6, 7], v - 1))
      )
    )
  ),
  scan: scene(
    '按键顺序遍历',
    ...[0, 1, 2, 3].map(
      i => step(
        `访问第 ${i + 1} 个键`,
        `上排按地址给四个分散的节点编号，依次访问位置 1、3、0、2。下排顺着数组读，两边这次都读到 ${i + 1}。`,
        row('树节点 · 按地址排列', mark([3, 1, 4, 2], [1, 3, 0, 2][i])),
        row('连续键数组', mark([1, 2, 3, 4], i))
      )
    )
  ),
  shift: scene(
    '在键 2 和 4 之间插入 3',
    step('插入前', '假设两条数组的容量都足够。键 4 和值 40 都在下标 2。', ...pair('1 2 *4 _', '10 20 *40 _')),
    step('给下标 2 腾位置', '把最后一对向右移一格。这里画的是位置变化，中间状态不供调用者访问。', ...pair('1 2 _ *4', '10 20 _ *40')),
    step('写入 (3, 30)', '键 3 和值 30 落在同一个下标。键 4 对应的值现在位于下标 3。', ...pair('1 2 *3 4', '10 20 *30 40'))
  ),
  equal: scene(
    'equal_range 找到哪一段？',
    step('找第一个不小于 b 的键', '跳过两个 a，左边界是下标 2。', ...pair('a a *b b c d d', '2 4 *1 3 5 6 7')),
    step('找第一个大于 b 的键', '下标 4 是 c，右边界指向它，但不包含它。', ...pair('a a b b *c d d', '2 4 1 3 *5 6 7')),
    step('区间 [2, 4)', '遍历下标 2 和 3，得到两个 b 对应的值。', ...pair('a a *b *b c d d', '2 4 *1 *3 5 6 7'))
  ),
  split: scene(
    '查找时何时才读值？',
    step('查找键 8', '从键数组中间的 5 开始，暂时不用读下面那一排。', ...pair('2 3 *5 8 9', 'A B C D E')),
    step('检查右半边', '9 比 8 大，往左缩小查找范围。', ...pair('2 3 5 8 *9', 'A B C D E')),
    step('确认下标 3', '找到键 8。如果只问键是否存在，可以停在这里。', ...pair('2 3 5 *8 9', 'A B C D E')),
    step('读取 values()[3]', '需要值时，再按相同下标读到 D。', ...pair('2 3 5 *8 9', 'A B C *D E'))
  ),
  proxy: scene(
    '通过迭代器改值',
    step('定位第二对', '迭代器来到下标 1，读到键 2 和值 20。', ...pair('1 *2 3', '10 *20 30')),
    step('保留键，修改值', '对可写的 flat_map，通过迭代器把对应的值改成 21。', ...pair('1 2 3', '10 *21 30')),
    step('再按键 2 查找', '键的顺序不变，重新查到的值是 21。', ...pair('1 *2 3', '10 *21 30'))
  ),
  adaptor: scene(
    '一个删除操作，两条序列',
    step('erase(2)', '从 flat_map 删除键 2，先在键容器中定位。', ...pair('1 *2 3 4', '10 20 30 40')),
    step('同一个下标 1', '值容器中对应的是 20。两条序列都要删除这个位置的元素。', ...pair('1 *2 3 4', '10 *20 30 40')),
    step('size = 3', '后两对一起补上空位。键和值仍按下标一一对应。', ...pair('1 *3 *4', '10 *30 *40'))
  ),
  mixed: scene(
    '用 vector 存键，用 deque 存值',
    ...[1, 2, 3].map(
      i => step(
        `下标 ${i} → (${i + 1}, ${(i + 1) * 10})`,
        '假设值序列从块首开始，每块两格。即使跨到下一块，键和值仍共用同一个逻辑下标。',
        row('vector · 键', mark([1, 2, 3, 4], i)),
        row('deque · 值的逻辑顺序', mark([10, 20, 30, 40], i)),
        row('值所在的块号', mark([0, 0, 1, 1], i), false)
      )
    )
  ),
} satisfies Record<string, Scene>
