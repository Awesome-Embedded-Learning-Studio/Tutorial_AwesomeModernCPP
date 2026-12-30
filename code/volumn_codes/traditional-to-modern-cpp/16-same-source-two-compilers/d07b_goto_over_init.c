// goto 跳过一个带初始化的声明:C 里合法,C++ 里不允许(对象没构造却要被析构)
int pick(int flag) {
    goto done;
    int x = 1; /* 被跳过的初始化 */
done:
    return flag;
}
