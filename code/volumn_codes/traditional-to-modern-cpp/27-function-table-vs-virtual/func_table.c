/* C:手写函数表(vtable 的前身),每个对象一个指向表的指针 */
#include <stdio.h>

typedef struct Shape Shape;
typedef struct ShapeOps {
    double (*area)(const Shape*);
    const char* (*name)(const Shape*);
} ShapeOps;

struct Shape {
    const ShapeOps* ops;
};

double shape_area(const Shape* s) {
    return s->ops->area(s);
}
const char* shape_name(const Shape* s) {
    return s->ops->name(s);
}

/* Circle */
typedef struct Circle {
    Shape base;
    double r;
} Circle;
static double circle_area(const Shape* s) {
    const Circle* c = (const Circle*)s;
    return 3.14159 * c->r * c->r;
}
static const char* circle_name(const Shape* s) {
    (void)s;
    return "circle";
}
static const ShapeOps circle_ops = {circle_area, circle_name};

/* Square */
typedef struct Square {
    Shape base;
    double side;
} Square;
static double square_area(const Shape* s) {
    const Square* q = (const Square*)s;
    return q->side * q->side;
}
static const char* square_name(const Shape* s) {
    (void)s;
    return "square";
}
static const ShapeOps square_ops = {square_area, square_name};

int main(void) {
    Circle c = {{&circle_ops}, 2.0};
    Square q = {{&square_ops}, 3.0};
    Shape* shapes[] = {(Shape*)&c, (Shape*)&q};
    for (int i = 0; i < 2; ++i)
        printf("%s area=%.2f\n", shape_name(shapes[i]), shape_area(shapes[i]));
    printf("sizeof Shape=%zu Circle=%zu ShapeOps=%zu\n", sizeof(Shape), sizeof(Circle),
           sizeof(ShapeOps));
    return 0;
}
