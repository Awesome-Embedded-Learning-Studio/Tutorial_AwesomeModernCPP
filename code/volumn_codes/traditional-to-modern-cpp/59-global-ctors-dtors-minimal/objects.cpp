extern "C" void emit(char);
struct Label {
    char end;
    Label(char begin, char finish) : end(finish) { emit(begin); }
    ~Label() { emit(end); }
};
Label first('A', 'a');
Label second('B', 'b');
