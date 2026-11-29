.pragma library

// Telltale symbols drawn on a 48 x 48 grid.
//   fill    filled outline (odd-even, so inner rectangles become holes)
//   stroke  lines drawn on top
//   cut     lines drawn in the background colour to separate shapes
//   text    letters placed in the middle

var turnLeft = {
    fill: "M3 24 L19 9 V18 H44 V30 H19 V39 Z"
}

var turnRight = {
    fill: "M45 24 L29 9 V18 H4 V30 H29 V39 Z"
}

var highBeam = {
    fill: "M27 11 C38 11 44 17 44 24 C44 31 38 37 27 37 C24 37 23 33 23 24 C23 15 24 11 27 11 Z",
    stroke: "M4 13 H17 M4 20 H17 M4 27 H17 M4 34 H17"
}

var lowBeam = {
    fill: "M27 11 C38 11 44 17 44 24 C44 31 38 37 27 37 C24 37 23 33 23 24 C23 15 24 11 27 11 Z",
    stroke: "M17 14 L5 18 M17 21 L5 25 M17 28 L5 32 M17 35 L5 39"
}

var parkingBrake = {
    stroke: "M9 24 A15 15 0 1 0 39 24 A15 15 0 1 0 9 24 Z M8 9 A21 21 0 0 0 8 39 M40 9 A21 21 0 0 1 40 39",
    text: "P",
    textSize: 17
}

var abs = {
    stroke: "M9 24 A15 15 0 1 0 39 24 A15 15 0 1 0 9 24 Z M8 9 A21 21 0 0 0 8 39 M40 9 A21 21 0 0 1 40 39",
    text: "ABS",
    textSize: 10
}

var esc = {
    fill: "M11 21 L15 12 C15.6 10.6 16.6 10 18 10 H30 C31.4 10 32.4 10.6 33 12 L37 21 "
        + "C38.8 21.4 40 22.6 40 24.5 V30 H8 V24.5 C8 22.6 9.2 21.4 11 21 Z "
        + "M17.6 13 H30.4 L33.2 20.4 H14.8 Z "
        + "M11 30 H18 V34 H11 Z M30 30 H37 V34 H30 Z",
    stroke: "M11 46 C15 43 10 40 14 37 M34 46 C38 43 33 40 37 37"
}

var checkEngine = {
    fill: "M8 20 H12 V16 H18 V13 H14 V10 H28 V13 H24 V16 H32 L36 20 H39 V17 H44 V33 H39 V30 H36 "
        + "L32 36 H17 L12 31 H8 V27 H5 V33 H2 V17 H5 V23 H8 Z"
}

var oilPressure = {
    fill: "M4 22 H11 V19 H8 V16 H18 V19 H15 V22 H28 L42 15 L45 17.5 L32 33 H11 V28 H7 "
        + "C5.3 28 4 26.7 4 25 Z "
        + "M43 25 C44.5 27.5 46 29.6 46 31.5 C46 33.2 44.7 34.5 43 34.5 "
        + "C41.3 34.5 40 33.2 40 31.5 C40 29.6 41.5 27.5 43 25 Z"
}

var battery = {
    fill: "M10 10 H17 V14 H10 Z M31 10 H38 V14 H31 Z",
    stroke: "M5 15 H43 V38 H5 Z M11 26.5 H19 M29 26.5 H37 M33 22.5 V30.5"
}

var coolant = {
    fill: "M18 30 A6 6 0 1 0 30 30 A6 6 0 1 0 18 30 Z",
    stroke: "M21 27 V8 A3 3 0 0 1 27 8 V27 M29 10 H34 M29 16 H34 M29 22 H34 "
        + "M4 42 C8 39 12 39 16 42 C20 45 24 45 28 42 C32 39 36 39 40 42 C41.5 43 42.8 43.5 44 43.5"
}

var seatbelt = {
    fill: "M21.5 8 A4.5 4.5 0 1 0 30.5 8 A4.5 4.5 0 1 0 21.5 8 Z "
        + "M19.5 15 H30.5 C32.4 15 34 16.6 34 18.5 V31 H30 V44 H20 V31 H16 V18.5 C16 16.6 17.6 15 19.5 15 Z",
    cut: "M38 13 L12 39",
    stroke: "M38 13 L12 39"
}

var fuel = {
    fill: "M8 8 C8 6.9 8.9 6 10 6 H24 C25.1 6 26 6.9 26 8 V40 H8 Z M12 10 V19 H22 V10 Z M5 40 H29 V44 H5 Z",
    stroke: "M26 23 H30.5 C32.4 23 34 24.6 34 26.5 V35 C34 36.7 35.3 38 37 38 "
        + "C38.7 38 40 36.7 40 35 V16 L35.5 11.5"
}
