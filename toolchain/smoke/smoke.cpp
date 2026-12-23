class Base {
public:
    virtual ~Base() {}
    virtual float Scale( float x ) const = 0;
};

class Half : public Base {
public:
    virtual float Scale( float x ) const;
    float k;
};

float Half::Scale( float x ) const {
    return x * k;
}

extern int counter;

float Apply( const Base *b, float v ) {
    counter++;
    return b->Scale( v ) * 2.0f;
}
