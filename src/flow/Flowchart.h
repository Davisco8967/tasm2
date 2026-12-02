#ifndef FLOWCHART_H
#define FLOWCHART_H

#include <string>
#include <vector>
#include "parser/ParseResult.h"

// Flowchart of a program, built from the parser output so that every edition
// (TASM2 Web, IDE, CLI, VS Code) draws exactly the same diagram.
//
// Symbols follow the convention used in Italian schools: oval for start and
// end, rectangle for processing, diamond for decisions, parallelogram for
// input/output (INT 21h services), rectangle with double sides for calls.
namespace Flowchart
{
    enum Shape
    {
        SHAPE_TERMINAL,
        SHAPE_PROCESS,
        SHAPE_DECISION,
        SHAPE_IO,
        SHAPE_CALL
    };

    struct Point
    {
        double x;
        double y;
    };

    struct Node
    {
        Shape shape;
        std::vector<std::string> pseudo;     // text in pseudocode mode
        std::vector<std::string> code;       // text in assembly mode
        std::vector<int> instructions;       // indices in ParseResult::codeLines
        int firstLine;                       // source lines covered (1-based, 0 = none)
        int lastLine;
        int order;                           // instruction index used to sort the column
        double x;                            // top-left corner and size, after layout
        double y;
        double width;
        double height;
    };

    struct Edge
    {
        int from;
        int to;
        std::string label;                   // "sì" / "no" for decisions
        std::vector<Point> points;           // polyline, last point is the arrow tip
        Point labelPosition;
        bool hasJunction;                    // dot where the edge joins another one
        Point junction;
    };

    struct Chart
    {
        std::string title;
        std::vector<Node> nodes;
        std::vector<Edge> edges;
        double x;                            // position of the chart in the diagram
        double y;
        double width;
        double height;
    };

    struct Options
    {
        bool pseudocode = true;              // false: show the assembly instructions
        bool ascii = false;                  // ASCII symbols only (<-, !=, ...) for fonts without them
        double charWidth = 8.4;              // monospace font, 14 px
        double lineHeight = 19.0;
    };

    struct Diagram
    {
        std::vector<Chart> charts;
        double width = 0;
        double height = 0;
    };

    Diagram build(const ParseResult &program, const Options &options);

    // standalone: a complete SVG file with its own colors ("light" or "dark");
    // otherwise only classes are emitted and the page styles the diagram.
    std::string toSvg(const Diagram &diagram, const Options &options, bool standalone, const std::string &theme);
}

#endif
