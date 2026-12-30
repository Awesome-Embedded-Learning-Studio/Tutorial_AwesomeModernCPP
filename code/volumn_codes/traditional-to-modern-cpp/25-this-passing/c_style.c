/* C 版:函数第一个参数是 struct 指针,手动传 */
typedef struct Point {
    int x;
    int y;
} Point;

int point_get_x(const Point* self) {
    return self->x;
}
void point_set_x(Point* self, int v) {
    self->x = v;
}
__attribute__((noinline)) int point_sum(const Point* self, int add) {
    return self->x + self->y + add;
}

int main(void) {
    Point p = {1, 2};
    point_set_x(&p, 10);
    return point_sum(&p, point_get_x(&p));
}
