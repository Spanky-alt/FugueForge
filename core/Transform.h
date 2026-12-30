#pragma once
#include "Theory.h"

namespace fugue {

enum class PitchMode { Chromatic, Diatonic, Contour };

// Everything an operation may need besides the notes themselves.
struct TransformContext {
    Key key;
    PitchMode mode = PitchMode::Chromatic;
    int axis = -1;      // inversion centre; -1 = first note of the line
    int length = 0;     // window length L used by the retrograde
    int grid = kDefaultGrid;
};

enum class OpKind { T, I, R, Scale };

// One generator of the transformation group. New operations: add an OpKind, a case in applyOp and one in opName.
struct Op {
    OpKind kind = OpKind::T;
    int a = 0;          // T: semitones or scale steps; Scale: numerator
    int b = 1;          // Scale: denominator
    bool operator==(const Op& o) const { return kind == o.kind && a == o.a && b == o.b; }
};

// Ops are stored in the order of application: {I, R} means R∘I.
struct Transformation {
    std::vector<Op> ops;
    PitchMode mode = PitchMode::Chromatic;
    bool isIdentity() const { return ops.empty(); }
    bool operator==(const Transformation& o) const { return ops == o.ops && mode == o.mode; }
};

Notes transpose(const Notes& in, int amount, const TransformContext& c);
Notes invert(const Notes& in, const TransformContext& c);
Notes retrograde(const Notes& in, int length);
Notes scaleTime(const Notes& in, int num, int den, int grid);

// Applies the chain; c.length is updated to the resulting window length.
Notes apply(const Transformation& t, const Notes& in, TransformContext& c);
int transformedLength(const Transformation& t, int length, int grid);

std::string formula(const Transformation& t, const std::string& arg = "S");
std::string encode(const Transformation& t);                                // e.g. "d:I,R,T7,x2/1"
bool decode(const std::string& text, Transformation& out, std::string& error);
std::string tag(const Transformation& t);                                   // short label for the piano roll

} // namespace fugue
