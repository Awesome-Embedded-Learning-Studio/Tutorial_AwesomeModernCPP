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

// Build both immutable sets once. The rows, highlighted slots, and sequences
// come from the same definitions in either language.
function makeTraces(en: boolean) {
  const t = (zh: string, english: string) => en ? english : zh
  const chain = (slots: string) => row(t('从头到尾 →', 'Head to tail →'), slots, false)
  const ring = (head: number, tail: number, slots: string, note: string) =>
    step(`head = ${head}　tail = ${tail}`, note, row(t('物理位置 · 留一格区分空和满', 'Slots · One slot left free'), slots))
  const heap = (action: string, slots: string, note: string) => step(action, note, row(t('最大堆 · 数组下标从 0 开始', 'Max-heap · Zero-based indices'), slots))
  const pair = (keys: string, values: string) => [row(t('键', 'Keys'), keys), row(t('值', 'Values'), values)]
  const cuckoo = (action: string, a: string, b: string, note: string) =>
    step(action, note, row(t('表一', 'Table 1'), a, true, 'table'), row(t('表二', 'Table 2'), b, true, 'table'))

  const buildList = scene(
    t('从链尾开始建链', 'Build a list from the tail'),
    step('Node* head = nullptr;', t('现在是空链。咱们从链尾开始，先创建装着 30 的节点。', 'The list is empty. Start at the tail by creating the node holding 30.')),
    step('Node* c = new Node{30, nullptr};', t('c 指向刚创建的节点。它在链尾，next 里存的是 nullptr。', 'c points to the new tail node. Its next pointer is nullptr.')),
    step('Node* b = new Node{20, c};', t(
      '把 c 存的地址写进新节点的 next。现在从 20 就能找到 30。',
      'Store the address in c in the new node’s next field. We can now get from 20 to 30.',
    )),
    step('Node* a = new Node{10, b};', t(
      '新节点的 next 指向装着 20 的节点。三个节点已经串好了，可 head 还是空的。',
      'The new node points to the node holding 20. All three are linked, but head is still null.',
    )),
    step('head = a;', t(
      '把 a 存的地址复制给 head。现在从 head 出发，就能依次读到 10、20 和 30。',
      'Copy the address in a to head. From head we can now read 10, 20, and 30 in order.',
    ))
  )

  const traces = {
    growth: scene(
      t('容量从 2 增到 4', 'Growing capacity from 2 to 4'),
      step(
        'size = 2　capacity = 2',
        t('旧数组已经装满，再追加 30 需要更大的空间。', 'The old array is full. We need more room to append 30.'),
        row(t('旧数组', 'Old array'), '10 20', true, 'storage'),
        row(t('准备申请的空间', 'Space to allocate'), '_ _ _ _')
      ),
      step(
        t('申请 4 格，复制两个元素', 'Allocate 4 slots and copy 2 elements'),
        t('先把 10 和 20 复制到新数组，旧数组还在。', 'First copy 10 and 20 to the new array. The old array is still there.'),
        row(t('旧数组', 'Old array'), '10 20', true, 'storage'),
        row(t('新数组', 'New array'), '*10 *20 _ _')
      ),
      step(
        'size = 3　capacity = 4',
        t(
          '释放旧数组，在新数组的下标 2 写入 30。末尾还空着一格。',
          'Free the old array and write 30 at index 2 in the new one. One slot is still free at the end.',
        ),
        row(t('旧数组已释放', 'Old array freed'), t('已释放', 'Freed'), false),
        row(t('新数组', 'New array'), '10 20 *30 _')
      )
    ),
    next: scene(
      t('沿 next 遍历链表', 'Traverse the list via next'),
      step('Node* p = head;', t(
        '用另一个指针 p 来走这条链。起初它和 head 指向同一个节点，读到的值是 10。',
        'Walk the list with a second pointer p. At first it points to the same node as head. The value is 10.',
      )),
      step('p = p->next;', t(
        '把 10 的 next 里存的地址交给 p。顺着箭头看，这正是 20 所在的地址。',
        'Give p the address in the next field of node 10. Follow the arrow: that’s the address of node 20.',
      )),
      step('p = p->next;', t(
        '再读一次 next，p 就指向了 30。咱们从头走了两步，head 还指着 10。',
        'Read next again and p points to 30. We’ve moved two steps from the front. Head still points to 10.',
      )),
      step('p = p->next;', t(
        '从链尾读到 nullptr，遍历结束。现在 p 为空，不能再读它指向的节点了。',
        'The tail’s next pointer is nullptr. Traversal is over. Now that p is null, we can’t dereference it.',
      ))
    ),
    front: scene(
      t('把 99 插到链表头部', 'Insert 99 at the front of the list'),
      step('head → 10', t('原有的三个节点依次相连。', 'The original three nodes are linked in order.'), chain('_ 10 20 30'), row(t('新节点的 next', 'New node’s next'), t('空', 'Null'), false)),
      step(
        '99.next → 10',
        t(
          '让新节点记住原来的表头。此时从 head 出发还看不到 99。',
          'Make the new node point to the old first node. We still can’t reach 99 from head.',
        ),
        chain('_ 10 20 30'),
        row(t('新节点的 next', 'New node’s next'), '*10', false)
      ),
      step('head → 99', t('更新 head，原有三个节点的 next 都没变。', 'Update head. None of the three original next pointers has changed.'), chain('*99 10 20 30'), row(t('新节点的 next', 'New node’s next'), '10', false))
    ),
    access: scene(
      t('取下标 3 的元素', 'Get the element at index 3'),
      ...[0, 1, 2, 3].map(
        i => step(
          t(`从表头走了 ${i} 步`, `Steps from head: ${i}`),
          i === 3 ? t('链表也找到了 40。下标从 0 数起，一共跟了三次指针。', 'The list has reached 40 too. Counting from zero, we followed three pointers.') : t(
            `数组可以直接算出 40 的地址。链表从头往后走，现在读到 ${(i + 1) * 10}。`,
            `In the array we can calculate the address of 40 directly. Walking the list from the head, we’re now at ${(i + 1) * 10}.`,
          ),
          row(t('数组 · 按下标访问', 'Array · Direct indexing'), '10 20 30 *40'),
          chain(mark([10, 20, 30, 40], i))
        )
      )
    ),
    splice: scene(
      t('把节点 11 到 13 接到 a 尾部', 'Splice nodes 11 through 13 onto the end of a'),
      ...[
        ['0 1 2 _ _ _', '10 11 12 13 14', t(
          '两条链各自相连。下面按遍历顺序画，格子不代表内存地址。',
          'Each list has its own chain. The cells show traversal order, not memory addresses.',
        )],
        ['0 1 *2 _ _ _', '10 *11 *12 *13 14', t(
          '选中从 11 开始、到 14 之前的三个节点。它们之间的顺序不变。',
          'Select the three nodes from 11 up to, but not including, 14. Their relative order stays the same.',
        )],
        ['0 1 2 *11 *12 *13', '10 14 _ _ _', t(
          '10 现在接到 14。沿 a 从 2 继续走会看到 11、12、13，节点地址没变。',
          'Now 10 links to 14. Follow a past 2 and you’ll see 11, 12, and 13. Their addresses haven’t changed.',
        )]
      ].map(
        ([a, b, n], i) => step(
          [t('剪接前', 'Before splice'), t('选取 [11, 14) 对应的节点', 'Select nodes in [11, 14)'), t('剪接后', 'After splice')][i],
          n,
          row(t('链表 a →', 'List a →'), a, false, 'list'),
          row(t('链表 b →', 'List b →'), b, false, 'list')
        )
      )
    ),
    ends: scene(
      t('同样放入 A、B、C，谁先出来？', 'Insert A, B, C. Which comes out first?'),
      ...[
        ['A _ _', 'A _ _', t('先放入 A。', 'Insert A first.')],
        ['A B _', 'A B _', t('再放入 B。', 'Then insert B.')],
        ['A B *C', '*A B C', t('放入 C。栈顶是 C，队头仍是 A。', 'Insert C. C is on top of the stack. A is still at the front of the queue.')],
        ['A B _', 'B C _', t(
          '栈弹出 C，队列取出 A。这里用数组模拟队列，B 和 C 都往左移一格。',
          'Pop C off the stack and take A from the queue. We model the queue with an array here, so B and C shift one slot left.',
        )]
      ].map(
        ([a, b, n], i) => step(
          [t('放入 A', 'Insert A'), t('放入 B', 'Insert B'), t('放入 C', 'Insert C'), t('各取出一个', 'Remove one from each')][i],
          n,
          row(t('栈 · 右端是栈顶', 'Stack · Top at right'), a),
          row(t('队列 · 左端是队头', 'Queue · Front at left'), b)
        )
      )
    ),
    ring: scene(
      t('写到末尾后，下一个数放哪？', 'Where does the next value go after the last slot?'),
      ring(0, 6, '1 2 3 4 5 6 _ _', t('先写入 1 到 6。tail 指向下一次要写的位置。', 'Write 1 through 6. The tail points to the next slot to write.')),
      ring(2, 6, '_ _ *3 4 5 6 _ _', t('取出 1 和 2，队头移到下标 2。', 'Remove 1 and 2. The front moves to index 2.')),
      ring(2, 7, '_ _ 3 4 5 6 *7 _', t('把 7 写在下标 6，下一格是数组末尾。', 'Write 7 at index 6. The next slot is the last one in the array.')),
      ring(2, 0, '_ _ 3 4 5 6 7 *8', t('写入 8 后，(7 + 1) % 8 等于 0。', 'After we write 8, (7 + 1) % 8 gives 0.')),
      ring(2, 1, '*9 _ 3 4 5 6 7 8', t(
        '9 写回下标 0。再推进 tail 就会遇到 head，所以队列已满。',
        'Write 9 back at index 0. Advancing tail again would reach head, so the queue is full.',
      ))
    ),
    blocks: scene(
      t('定位 d[421]', 'Locating d[421]'),
      step(
        t('每块 128 格', '128 slots per block'),
        t(
          '假设首元素在第一块的开头。先把 421 分成整块和块内偏移。',
          'Assume the first element starts the first block. Break 421 down into whole blocks and an offset.',
        ),
        row(t('各块的起始下标', 'First index in each block'), '0 128 256 384 512'),
        row(t('目标所在块', 'Target block'), '_ _ _ _ _', false)
      ),
      step(
        t('421 ÷ 128 = 3 余 37', '421 ÷ 128 = 3 remainder 37'),
        t('跳过三个完整块，在块表下标 3 取得地址。', 'Skip three full blocks. Get the address at index 3 in the block map.'),
        row(t('各块的起始下标', 'First index in each block'), '0 128 256 *384 512'),
        row(t('块内偏移 35 到 39 对应的下标', 'Indices at offsets 35–39'), '419 420 421 422 423', false)
      ),
      step(
        '384 + 37 = 421',
        t('从这块的开头数到偏移 37，就找到了目标。', 'Count to offset 37 from the start of the block to find the element.'),
        row(t('各块的起始下标', 'First index in each block'), '0 128 256 *384 512'),
        row(t('块内偏移 35 到 39 对应的下标', 'Indices at offsets 35–39'), '419 420 *421 422 423', false)
      )
    ),
    modulo: scene(
      t('同一批数，换个模数', 'Same numbers, different modulus'),
      ...[0, 1, 2, 3].map(
        i => step(
          t(`插入 ${i * 100}`, `Insert ${i * 100}`),
          t(
            `只画已经插入的键对应的桶号。对 100 取模都得到 0，对 101 取模这次得到 ${i * 100 % 101}。`,
            `Only buckets for keys already inserted are shown. All give 0 modulo 100. This key gives ${i * 100 % 101} modulo 101.`,
          ),
          ...[100, 101].map(m => row(t(`对 ${m} 取模`, `Modulo ${m}`), mark([0, 1, 2, 3].map(j => j <= i ? j * 100 % m : '_'), i), false))
        )
      )
    ),
    rehash: scene(
      t('换桶后，键 99 在哪？', 'Where is key 99 after rehashing?'),
      step(
        '99 % 13 = 8',
        t(
          '用整数本身作哈希值。42 和 99 原来分别挂在桶 3 和桶 8。',
          'Use the integers themselves as hash values. Initially, 42 and 99 are in buckets 3 and 8 respectively.',
        ),
        row(t('节点的键', 'Node keys'), '42 99', false),
        row(t('桶号 · 共 13 个桶', 'Bucket index · 13 buckets'), '3 *8', false)
      ),
      step(
        '42 % 29 = 13',
        t(
          '改用 29 个桶，先算出 42 的新桶号。下面只列已经算好的结果。',
          'Switch to 29 buckets. Find the new bucket for 42 first. Only results calculated so far are shown.',
        ),
        row(t('节点的键', 'Node keys'), '*42 99', false),
        row(t('桶号 · 共 29 个桶', 'Bucket index · 29 buckets'), '*13 _', false)
      ),
      step(
        '99 % 29 = 12',
        t(
          '99 从桶 8 换到桶 12。链地址表只要改链接，不必复制节点。',
          'Key 99 moves from bucket 8 to bucket 12. In a chained table we only have to change links, not copy nodes.',
        ),
        row(t('节点的键', 'Node keys'), '42 *99', false),
        row(t('桶号 · 共 29 个桶', 'Bucket index · 29 buckets'), '13 *12', false)
      )
    ),
    bst: scene(
      t('在搜索树里找 60', 'Find 60 in the search tree'),
      ...[t('60 大于根节点 50，去右子树。', '60 is greater than the root, 50. Take the right subtree.'), t('60 小于 70，走向它的左孩子。', '60 is less than 70. Take its left child.'), t(
        '读到 60。路径只经过三层，没有访问 30 的子树。',
        'Found 60. We visited only three levels and skipped the entire subtree rooted at 30.',
      )].map(
        (note, i) => step(
          ['60 > 50', '60 < 70', '60 = 60'][i],
          note,
          row(t('根', 'Root'), i === 0 ? '*50' : '50', false),
          row(t('第二层', 'Level 2'), i === 1 ? '30 *70' : '30 70', false),
          row(t('第三层', 'Level 3'), i === 2 ? '20 40 *60 80' : '20 40 60 80', false)
        )
      )
    ),
    heap: scene(
      t('沿下标追踪上浮和下沉', 'Sift up and down by index'),
      heap(t('插入 10', 'Insert 10'), '9 6 4 1 5 3 2 1#leaf *10', t('新元素在下标 8，父节点在下标 3。', 'The new element is at index 8 and its parent is at index 3.')),
      heap('8 → 3', '9 6 4 *10 5 3 2 1#leaf 1', t('10 比 1 大，交换后再和 6 比。', '10 is greater than 1. Swap them and compare with 6.')),
      heap('3 → 1', '9 *10 4 6 5 3 2 1#leaf 1', t('10 又超过了 6，只剩根节点 9。', '10 beats 6 too. Only the root, 9, remains.')),
      heap('1 → 0', '*10 9 4 6 5 3 2 1#leaf 1', t('10 成为新的堆顶。', '10 is the new root.')),
      heap(t('移除 10', 'Remove 10'), '*1 9 4 6 5 3 2 1#leaf _', t('用末尾的 1 补到根。两个孩子里 9 较大。', 'Move the last 1 to the root. The larger of the two children is 9.')),
      heap('0 → 1', '9 *1 4 6 5 3 2 1#leaf _', t('交换后再看 6 和 5，选 6。', 'After the swap, compare 6 and 5. Choose 6.')),
      heap('1 → 3', '9 6 4 *1 5 3 2 1#leaf _', t('剩下的孩子也是 1，不必继续交换。', 'The remaining child is also 1. No more swaps needed.'))
    ),
    choose: scene(
      t('同一批数，下一步要取谁？', 'Same input. Which value do we need next?'),
      ...[
        [t('取下标 1', 'Get index 1'), t('数组', 'Array'), '8 *2 9 4', t('数组按位置找，第二个元素是 2。', 'Index the array by position. Its second element is 2.')],
        [t('取最早放入的数', 'Get the earliest value'), t('队列', 'Queue'), '*8 2 9 4', t('队头保留最先放入的 8。', 'The first value we inserted, 8, is at the front.')],
        [t('取最近放入的数', 'Get the latest value'), t('栈', 'Stack'), '8 2 9 *4', t('栈顶是最后放入的 4。', 'The last value we inserted, 4, is on top.')],
        [t('取最大值', 'Get the largest value'), t('最大堆', 'Max-heap'), '8 2 *9 4', t(
          '堆顶给出 9。图中标出它在输入里的位置，并非建堆后的布局。',
          'The root gives us 9. The picture marks its position in the input, not its position in the heap.',
        )]
      ].map(
        ([job, name, slots, n]) => step(`${job} → ${name}`, n, row(t('原始输入 · 从左到右', 'Original input · Left to right'), slots))
      )
    ),
    factors: scene(
      t('从容量 4 开始追加', 'Appending from a capacity of 4'),
      ...[[4, 4, 4], [5, 8, 6], [7, 8, 9], [9, 16, 9], [10, 16, 13]].map(
        ([n, a, b]) => step(
          t(`已有 ${n} 个元素`, `${n} elements`),
          t(
            `以 16 格为满刻度，扩容时向下取整。此刻两种方案各空出 ${a - n} 格和 ${b - n} 格。`,
            `The full scale is 16 slots. Round down when growing. The two strategies now leave ${a - n} and ${b - n} slots free respectively.`,
          ),
          bar(t('翻倍后的容量', 'Capacity · ×2'), a, 16),
          bar(t('按 1.5 倍增长的容量', 'Capacity · ×1.5'), b, 16)
        )
      )
    ),
    sharing: scene(
      t('给同一条链加一个入口', 'Another way into the same list'),
      step('ab → A', t('从 ab 出发，A 的下一格是 B。', 'Starting from ab, B comes after A.'), chain('_ A B _')),
      step('B.next → C', t('让尾节点 B 指向 C，现在从 ab 出发能读到三个字母。', 'Point the tail node B at C. Now three letters are reachable from ab.'), chain('_ A B *C')),
      step('z → Z → A', t(
        '新建 Z，让它也指向 A。ab 仍从 A 开始，两个入口共享后面的三个节点。',
        'Create Z and point it at A too. The ab list still starts at A. Both entry points share the last three nodes.',
      ), chain('*Z A B C'))
    ),
    brackets: scene(
      t('只读算式中的括号', 'Reading only the parentheses in an expression'),
      ...[1, 2, 3, 2, 1, 0].map(
        (depth, i) => step(
          t(`栈深 ${depth}`, `Stack depth: ${depth}`),
          i < 3 ? t(`读到左括号，压入第 ${depth} 层。`, `Opening parenthesis. Push level ${depth}.`) : t(
            `右括号与第 ${depth + 1} 层配对。${depth ? '退回外面一层。' : '栈空了，三对括号全部匹配。'}`,
            `The closing parenthesis matches level ${depth + 1}. ${depth ? 'Back out one level.' : 'The stack is empty. All three pairs match.'}`,
          ),
          row(t('按原式从左向右读', 'Read from left to right'), mark(['(', '(', '(', ')', ')', ')'], i), false),
          row(t('栈 · 右端弹出', 'Stack · Pop at right'), mark([1, 2, 3].map(n => n <= depth ? n : '_'), depth - 1), false)
        )
      )
    ),
    probe: scene(
      t('插入和查找走同一条路', 'Insertion and lookup take the same path'),
      step('8 % 7 = 1', t('沿用七格小表。下标 1 已经存了 1，试下一格。', 'Back to our seven slots. Index 1 already holds 1. Try the next slot.'), row(t('插入 8', 'Insert 8'), '_ *1 _ _ _ _ _')),
      step(t('写到下标 2', 'Write at index 2'), t('下标 2 为空，把 8 放在这里。', 'Index 2 is empty. Put 8 here.'), row(t('插入 8', 'Insert 8'), '_ 1 *8 _ _ _ _')),
      step(t('查找也从下标 1 开始', 'Look up 8 starting at index 1'), t('重新计算 8 的起点，读到 1，还得往后走。', 'Recalculate the starting slot for 8. We see 1, so keep going.'), row(t('查找 8', 'Find 8'), '_ *1 8 _ _ _ _')),
      step(t('第二次比较命中', 'Match on the second comparison'), t('在下标 2 找到 8。起始位置和最终位置不一定相同。', 'Found 8 at index 2. Its initial and final slots need not be the same.'), row(t('查找 8', 'Find 8'), '_ 1 *8 _ _ _ _'))
    ),
    height: scene(
      t('顺序插入时，树高落在哪？', 'How tall is the tree after sorted insertions?'),
      ...[[10, 3.46, 4, 4.84], [100, 6.66, 7, 9.28], [1000, 9.97, 10, 14.03]].map(
        ([n, l, h, u]) => step(
          t(`顺序插入 1 到 ${n}`, `Insert 1 through ${n} in order`),
          t(
            `按文中实验读数，${l} ≤ ${h} ≤ ${u}。三条刻度都画到 15 层。`,
            `From the measurements in the article, ${l} ≤ ${h} ≤ ${u}. All three scales go up to 15 levels.`,
          ),
          bar(t('下界', 'Lower bound'), l, 15),
          bar(t('实验树高', 'Measured height'), h, 15),
          bar(t('上界', 'Upper bound'), u, 15)
        )
      )
    ),
    combine: scene(
      t('把两条红链并回父节点', 'Merge two red links into their parent nodes'),
      step(
        t('r 表示红，b 表示黑', 'r = red, b = black'),
        t(
          '从实验右子树开始。8 是 6 的红孩子，10 是 9 的红孩子。',
          'Start with the right subtree in the experiment. The red children are 8 under 6 and 10 under 9.',
        ),
        row(t('父节点及其红孩子', 'Parent and red child'), '6b *8r', false),
        row(t('下一层的黑节点及其红孩子', 'Next level · Black nodes and red children'), '5b 7b 9b *10r', false)
      ),
      step(
        t('9 和 10 合成一个节点', 'Combine 9 and 10 in one node'),
        t('下面每一格表示一个多路节点。9 和 10 共用一格。', 'Each cell below represents one multiway node. Keys 9 and 10 share a cell.'),
        row(t('父节点及其红孩子', 'Parent and red child'), '6b 8r', false),
        row(t('三个孩子', 'Three children'), '5 7 *9,10', false)
      ),
      step(
        t('6 和 8 合成一个节点', 'Combine 6 and 8 in one node'),
        t(
          '键 5 小于 6，7 介于 6 和 8 之间，9 和 10 都大于 8。',
          'Key 5 is below 6, key 7 is between 6 and 8, and both 9 and 10 are above 8.',
        ),
        row(t('一个节点，两个键', 'One node, two keys'), '*6,8', false),
        row(t('三个孩子', 'Three children'), '5 7 9,10', false)
      )
    ),
    directions: scene(
      t('三个数，两种堆顶', 'Three numbers, two different roots'),
      step(
        t('输入 1、2、3', 'Input: 1, 2, 3'),
        t('这里按层画出数组，第一格是根。', 'We show the array in level order. The first cell is the root.'),
        row(t('逐个插入最小堆', 'Min-heap · Insert one by one'), '*1 _ _', false),
        row(t('准备建最大堆', 'Before building the max-heap'), '1 2 3', false)
      ),
      step(
        t('分别比较父子', 'Compare parents with children'),
        t(
          '最小堆里的 2 不必上浮。最大堆里，根 1 要和较大的孩子 3 交换。',
          'In the min-heap, 2 stays put. In the max-heap, swap root 1 with the larger child, 3.',
        ),
        row(t('逐个插入最小堆', 'Min-heap · Insert one by one'), '1 *2 _', false),
        row(t('准备建最大堆', 'Before building the max-heap'), '*1 2 *3', false)
      ),
      step(t('比较两个根', 'Compare the roots'), t(
        '最小堆再插入 3，根仍是 1。最大堆完成交换，根是 3。',
        'Insert 3 into the min-heap. The root stays 1. After the swap in the max-heap, the root is 3.',
      ), row(t('最小堆', 'Min-heap'), '*1 2 3', false), row(t('最大堆', 'Max-heap'), '*3 2 1', false))
    ),
    stride: scene(
      t('跨过一条缓存行', 'Crossing a cache line'),
      ...[0, 1, 15, 16, 32].map(
        i => step(
          t(`偏移 ${i * 4} 字节`, `Offset: ${i * 4} bytes`),
          t(
            `假设首地址按 64 字节对齐，每个元素 4 字节。下标 ${i} 在第 ${Math.floor(i / 16) + 1} 条缓存行内，行内偏移 ${i * 4 % 64} 字节。`,
            `Assume a 64-byte-aligned base and 4-byte elements. Index ${i} falls in cache line ${Math.floor(i / 16) + 1}, at byte offset ${i * 4 % 64} within it.`,
          ),
          row(t('每格标出一行的首个下标', 'First index in each line'), mark([0, 16, 32, 48], Math.floor(i / 16)), false),
          bar(t('行内已到达的位置（字节，含当前元素）', 'Bytes through this element'), i * 4 % 64 + 4, 64)
        )
      )
    ),
    chains: scene(
      t('同样四个键，查找要比几次？', 'Four keys. How many comparisons to find one?'),
      ...[0, 1, 2, 3].map(
        i => step(
          t(`在长链中比较第 ${i + 1} 次`, `Long chain · Comparison ${i + 1}`),
          i < 3 ? t(
            '查 D。分散时直接在对应桶找到它，集中时还要沿链走。',
            'Look for D. With separate buckets we find it immediately. In one bucket we have to keep walking.',
          ) : t(
            '在长链末尾才遇到 D。这里只数键比较，不计计算桶号的时间。',
            'D is at the very end of the long chain. We’re counting key comparisons only, not the time spent computing the bucket index.',
          ),
          row(t('四个桶 · 每桶一个键', 'Four buckets · One key each'), 'A B C *D'),
          row(t('同一个桶 · 按链上顺序', 'One bucket · Chain order'), mark(['A', 'B', 'C', 'D'], i), false)
        )
      )
    ),
    cuckoo: scene(
      t('插入 5 时，谁换了位置？', 'Who moves when we insert 5?'),
      cuckoo(t('待插入 5', 'Insert 5'), '1 _ *3 2', '_ _ _ *4', t('5 的两个候选位置分别由 3 和 4 占着。先换出表一的 3。', 'The two possible slots for 5 hold 3 and 4. First displace 3 from table 1.')),
      cuckoo(t('第一次换位 · 手里是 3', 'First swap · Holding 3'), '1 _ *5 2', '_ _ _ 4', t('3 的另一个位置是表二下标 3，那里有 4。', 'The other slot for 3 is at index 3 in table 2. It holds 4.')),
      cuckoo(t('第二次换位 · 手里是 4', 'Second swap · Holding 4'), '1 _ 5 2', '_ _ _ *3', t('4 回到表一找下标 0，这里还有 1。', 'Key 4 goes back to index 0 in table 1. Key 1 is there.')),
      cuckoo(t('第三次换位 · 手里是 1', 'Third swap · Holding 1'), '*4 _ 5 2', '_ _ _ 3', t('1 的备用位置在表二下标 0，正好为空。', 'The alternative for 1 is index 0 in table 2, which is empty.')),
      cuckoo(t('写入空格，结束', 'Fill the empty slot and stop'), '4 _ 5 2', '*1 _ _ 3', t('两张表共存了五个键。最后写入空格没有再换出其他键。', 'Together the two tables hold five keys. The last write displaced no other key.'))
    ),
    compact: scene(
      t('从索引格找到条目', 'From an index slot to an entry'),
      step(
        t('先插入 A，再插入 B', 'Insert A, then B'),
        t(
          '假设 A 从槽 5 开始，B 从槽 1 开始。索引格存的是条目下标。',
          'Suppose A starts at slot 5 and B at slot 1. Index slots hold entry indices.',
        ),
        row(t('索引表', 'Indices'), '_ 1 _ _ _ 0 _ _'),
        row(t('条目表', 'Entries'), 'A B')
      ),
      step(t('查 B → 槽 1', 'Find B → Slot 1'), t('在槽 1 读到数字 1，接着去条目表。', 'Slot 1 holds the number 1. Now look in the entries array.'), row(t('索引表', 'Indices'), '_ *1 _ _ _ 0 _ _'), row(t('条目表', 'Entries'), 'A B')),
      step(
        t('条目 1 → B', 'Entry 1 → B'),
        t(
          '核对键确实是 B。按插入顺序遍历时，条目表中 A 仍排在 B 之前。',
          'Check that the key is B. Iterating in insertion order still visits A before B.',
        ),
        row(t('索引表', 'Indices'), '_ *1 _ _ _ 0 _ _'),
        row(t('条目表', 'Entries'), 'A *B')
      )
    ),
    comparison: scene(
      t('顺序插入一千个键', 'Insert a thousand keys in order'),
      step(t('树高 · 单位是层', 'Tree height in levels'), t('这组输入下，AVL 比红黑树少七层。', 'With this input, the AVL tree has seven fewer levels than the red-black tree.'), bar('AVL', 10, 17), bar(t('红黑树', 'Red-black tree'), 17, 17)),
      step(t('旋转次数 · 重新从 0 计到 1000', 'Rotations · Scale reset to 0–1000'), t('两棵树的旋转次数只相差 7 次。', 'The rotation counts differ by just seven.'), bar('AVL', 990, 1000), bar(t('红黑树', 'Red-black tree'), 983, 1000)),
      step(
        t('只看红黑树的修复记录', 'Red-black tree repairs only'),
        t(
          '变色按修复回合统计。一次变色修复可以修改多个节点，不能把两条的长度当成耗时。',
          'We count recoloring rounds. One round may change several nodes. Bar length does not measure elapsed time.',
        ),
        bar(t('旋转次数', 'Rotations'), 983, 1000),
        bar(t('变色修复回合', 'Recoloring rounds'), 978, 1000)
      )
    ),
    heapify: scene(
      t('从最后一个父节点开始建堆', 'Build a heap starting at the last parent'),
      heap(t('n = 7，起点是 2', 'n = 7, start at 2'), '1 2 *3 4 5 6 7', t(
        '下标 3 到 6 都是叶子。从下标 2 开始，把 3 和较大的孩子 7 交换。',
        'Indices 3 through 6 are leaves. Start at index 2. Swap 3 with its larger child, 7.',
      )),
      heap(t('处理下标 1', 'Process index 1'), '1 *2 7 4 5 6 3', t('2 的孩子是 4 和 5，选 5。', 'The children of 2 are 4 and 5. Choose 5.')),
      heap(t('处理下标 0', 'Process index 0'), '*1 5 7 4 2 6 3', t('根的孩子是 5 和 7，让 7 升到根。', 'The children of the root are 5 and 7. Move 7 up to the root.')),
      heap(t('继续下沉', 'Keep sifting down'), '7 5 *1 4 2 6 3', t('1 现在落在下标 2，还小于孩子 6。', '1 is now at index 2, still smaller than its child, 6.')),
      heap(t('建堆完成', 'Heap complete'), '7 5 6 4 2 *1 3', t('1 到达叶子。三个父节点分别下沉了 1、1、2 层。', '1 reaches a leaf. The three parents moved down 1, 1, and 2 levels respectively.'))
    ),
    page: scene(
      t('一页能放几根孩子指针？', 'How many child pointers fit on a page?'),
      ...[4, 8, 16].map(
        k => {
          const m = Math.floor((4096 - 16 + k) / (8 + k))
          return step(
            t(`每个键 ${k} 字节，最多 ${m} 个孩子`, `${k} bytes per key, up to ${m} children`),
            t(
              `每页 4096 字节，页头占 16 字节。${m} 根指针搭配 ${m - 1} 个键，再多一个孩子就放不下了。`,
              `A page has 4096 bytes, including a 16-byte header. With ${m} pointers and ${m - 1} keys, there’s no room for another child.`,
            ),
            bar(t('指针占用（字节）', 'Pointers (bytes)'), 8 * m, 4096),
            bar(t('键占用（字节）', 'Keys (bytes)'), k * (m - 1), 4096)
          )
        }
      )
    ),

    sorted: scene(
      t('把无序输入变成有序集合', 'From unsorted input to a sorted set'),
      step(t('收集输入', 'Collect input'), t(
        '先把四个数放在数组里。这时还不能按升序二分查找。',
        'Store the four numbers in an array. It isn’t sorted yet, so we can’t use ascending binary search.',
      ), row(t('数组', 'Array'), '7 1 4 1')),
      step(t('按升序排序', 'Sort in ascending order'), t('两个 1 现在相邻。', 'The two copies of 1 are now adjacent.'), row(t('数组', 'Array'), '*1 *1 4 7')),
      step(t('去掉重复的 1', 'Remove the duplicate 1'), t('保留一个 1。现在可以从中间的 4 开始二分查找。', 'Keep one copy of 1. Now we can start a binary search at 4 in the middle.'), row(t('数组', 'Array'), '1 *4 7'))
    ),
    lookup: scene(
      t('查找键 6：树与数组', 'Finding key 6 in a tree and an array'),
      ...[4, 6, 5].map(
        (v, i) => step(
          [t('从 4 开始', 'Start at 4'), t('缩到右半边', 'Narrow to the right half'), t('确定左边界', 'Locate the lower bound')][i],
          [
            t('树根和数组中点都是 4，目标更大。', 'The tree root and the midpoint of the array both hold 4. Our target is larger.'),
            t(
              '树在右孩子处找到 6。数组用 lower_bound，还要检查更左边有没有不小于 6 的键。',
              'The tree finds 6 at its right child. The array uses lower_bound and must still check for an earlier key at least as large as 6.',
            ),
            t('5 小于目标，边界就在下标 5。核对该处的键是 6。', '5 is below the target, so the boundary is index 5. Check that its key is 6.')
          ][i],
          row(t('搜索树 · 已访问的路径', 'Search tree · Visited path'), i === 0 ? '*4 _' : '4 *6', false),
          row(t('有序数组 · 当前比较位置', 'Sorted array · Current comparison'), mark([1, 2, 3, 4, 5, 6, 7], v - 1))
        )
      )
    ),
    scan: scene(
      t('按键顺序遍历', 'Iterate in key order'),
      ...[0, 1, 2, 3].map(
        i => step(
          t(`访问第 ${i + 1} 个键`, `Visit key ${i + 1}`),
          t(
            `上排按地址给四个分散的节点编号，依次访问位置 1、3、0、2。下排顺着数组读，两边这次都读到 ${i + 1}。`,
            `The scattered nodes above are numbered by address. Visit slots 1, 3, 0, and 2. Below, read the array in order. Both yield ${i + 1} this time.`,
          ),
          row(t('树节点 · 按地址排列', 'Tree nodes · Address order'), mark([3, 1, 4, 2], [1, 3, 0, 2][i])),
          row(t('连续键数组', 'Contiguous key array'), mark([1, 2, 3, 4], i))
        )
      )
    ),
    shift: scene(
      t('在键 2 和 4 之间插入 3', 'Insert 3 between keys 2 and 4'),
      step(t('插入前', 'Before insertion'), t('假设两条数组的容量都足够。键 4 和值 40 都在下标 2。', 'Assume both arrays have room. Key 4 and value 40 are at index 2.'), ...pair('1 2 *4 _', '10 20 *40 _')),
      step(t('给下标 2 腾位置', 'Make room at index 2'), t(
        '把最后一对向右移一格。这里画的是位置变化，中间状态不供调用者访问。',
        'Move the last pair one slot to the right. We show the movement here, not an intermediate state callers can access.',
      ), ...pair('1 2 _ *4', '10 20 _ *40')),
      step(t('写入 (3, 30)', 'Write (3, 30)'), t(
        '键 3 和值 30 落在同一个下标。键 4 对应的值现在位于下标 3。',
        'Key 3 and value 30 share an index. The value for key 4 is now at index 3.',
      ), ...pair('1 2 *3 4', '10 20 *30 40'))
    ),
    equal: scene(
      t('equal_range 找到哪一段？', 'Which interval does equal_range find?'),
      step(t('找第一个不小于 b 的键', 'First key not less than b'), t('跳过两个 a，左边界是下标 2。', 'Skip the two a keys. The lower bound is at index 2.'), ...pair('a a *b b c d d', '2 4 *1 3 5 6 7')),
      step(t('找第一个大于 b 的键', 'First key greater than b'), t('下标 4 是 c，右边界指向它，但不包含它。', 'Index 4 holds c. The upper bound points there but excludes it.'), ...pair('a a b b *c d d', '2 4 1 3 *5 6 7')),
      step(t('区间 [2, 4)', 'Interval [2, 4)'), t('遍历下标 2 和 3，得到两个 b 对应的值。', 'Visit indices 2 and 3 to get the values for both b keys.'), ...pair('a a *b *b c d d', '2 4 *1 *3 5 6 7'))
    ),
    split: scene(
      t('查找时何时才读值？', 'When does a lookup read the value?'),
      step(t('查找键 8', 'Find key 8'), t('从键数组中间的 5 开始，暂时不用读下面那一排。', 'Start at 5 in the middle of the keys. No need to read the lower row yet.'), ...pair('2 3 *5 8 9', 'A B C D E')),
      step(t('检查右半边', 'Check the right half'), t('9 比 8 大，往左缩小查找范围。', '9 is greater than 8, so move the upper bound left.'), ...pair('2 3 5 8 *9', 'A B C D E')),
      step(t('确认下标 3', 'Confirm index 3'), t('找到键 8。如果只问键是否存在，可以停在这里。', 'Found key 8. If you just need to know whether it exists, stop here.'), ...pair('2 3 5 *8 9', 'A B C D E')),
      step(t('读取 values()[3]', 'Read values()[3]'), t('需要值时，再按相同下标读到 D。', 'If you need the value, read D at the same index.'), ...pair('2 3 5 *8 9', 'A B C *D E'))
    ),
    proxy: scene(
      t('通过迭代器改值', 'Change a value through an iterator'),
      step(t('定位第二对', 'Locate the second pair'), t('迭代器来到下标 1，读到键 2 和值 20。', 'At index 1 the iterator reads key 2 and value 20.'), ...pair('1 *2 3', '10 *20 30')),
      step(t('保留键，修改值', 'Keep the key, change the value'), t(
        '对可写的 flat_map，通过迭代器把对应的值改成 21。',
        'In a writable flat_map, change the associated value to 21 through the iterator.',
      ), ...pair('1 2 3', '10 *21 30')),
      step(t('再按键 2 查找', 'Look up key 2 again'), t('键的顺序不变，重新查到的值是 21。', 'Key order hasn’t changed. The new lookup returns 21.'), ...pair('1 *2 3', '10 *21 30'))
    ),
    adaptor: scene(
      t('一个删除操作，两条序列', 'One erase, two sequences'),
      step('erase(2)', t('从 flat_map 删除键 2，先在键容器中定位。', 'To erase key 2 from flat_map, locate it in the key container first.'), ...pair('1 *2 3 4', '10 20 30 40')),
      step(t('同一个下标 1', 'The same index: 1'), t('值容器中对应的是 20。两条序列都要删除这个位置的元素。', 'The corresponding value is 20. Both sequences need to erase this position.'), ...pair('1 *2 3 4', '10 *20 30 40')),
      step('size = 3', t(
        '后两对一起补上空位。键和值仍按下标一一对应。',
        'Both following pairs shift to fill the gap. The indices still line up keys and values.',
      ), ...pair('1 *3 *4', '10 *30 *40'))
    ),
    mixed: scene(
      t('用 vector 存键，用 deque 存值', 'A vector of keys and a deque of values'),
      ...[1, 2, 3].map(
        i => step(
          t(`下标 ${i} → (${i + 1}, ${(i + 1) * 10})`, `Index ${i} → (${i + 1}, ${(i + 1) * 10})`),
          t(
            '假设值序列从块首开始，每块两格。即使跨到下一块，键和值仍共用同一个逻辑下标。',
            'Assume the values start at a block boundary, two per block. Even across blocks, keys and values share the same logical index.',
          ),
          row(t('vector · 键', 'vector · Keys'), mark([1, 2, 3, 4], i)),
          row(t('deque · 值的逻辑顺序', 'deque · Logical value order'), mark([10, 20, 30, 40], i)),
          row(t('值所在的块号', 'Block holding the value'), mark([0, 0, 1, 1], i), false)
        )
      )
    ),
  } satisfies Record<string, Scene>
  return { buildList, traces }
}

export const zhTraces = makeTraces(false)
export const enTraces = makeTraces(true)
