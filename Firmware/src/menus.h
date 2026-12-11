/**
 * @file menus.h
 * @brief Define the local Main and Sketcher layouts and their hold menus.
 *
 * Requirements: root entries map to a four-column, three-row grid in
 * row-major order. Keep Measure in the fourth Main slot. Keep Centered
 * Circle as the Sketcher Circle tap action and Construction Geometry as
 * a top-level entry. Submenus may use up to 11 entries because the last
 * slot is reserved for Back. Command IDs must be recognized by the host
 * and also serve as icon lookup keys.
 */
#pragma once

#include <stddef.h>

/**
 * @brief Pair a label and default tap command with optional hold choices.
 * options and optionCount describe the submenu. A leaf has no options.
 */
struct MenuEntry {
    const char *label;
    const char *command;
    const MenuEntry *options;
    size_t optionCount;
};

constexpr MenuEntry mainMenuOptions2[] = {
    {"New Sketch", "PartDesign_NewSketch", nullptr, 0},
    {"Validate Sketch", "Sketcher_ValidateSketch", nullptr, 0},
};

constexpr MenuEntry mainMenuOptions5[] = {
    {"Pad", "PartDesign_Pad", nullptr, 0},
    {"Additive Loft", "PartDesign_AdditiveLoft", nullptr, 0},
    {"Additive Pipe", "PartDesign_AdditivePipe", nullptr, 0},
};

constexpr MenuEntry mainMenuOptions6[] = {
    {"Pocket", "PartDesign_Pocket", nullptr, 0},
    {"Hole", "PartDesign_Hole", nullptr, 0},
};

constexpr MenuEntry mainMenuOptions7[] = {
    {"Additive Pipe", "PartDesign_AdditivePipe", nullptr, 0},
    {"Subtractive Pipe", "PartDesign_SubtractivePipe", nullptr, 0},
    {"Additive Loft", "PartDesign_AdditiveLoft", nullptr, 0},
    {"Subtractive Loft", "PartDesign_SubtractiveLoft", nullptr, 0},
};

constexpr MenuEntry mainMenuOptions8[] = {
    {"Revolve", "PartDesign_Revolution", nullptr, 0},
    {"Groove", "PartDesign_Groove", nullptr, 0},
};

constexpr MenuEntry mainMenuOptions9[] = {
    {"Fillet", "PartDesign_Fillet", nullptr, 0},
    {"Chamfer", "PartDesign_Chamfer", nullptr, 0},
};

constexpr MenuEntry mainMenuOptions11[] = {
    {"MultiTransform", "PartDesign_MultiTransform", nullptr, 0},
    {"Mirror Pattern", "PartDesign_Mirrored", nullptr, 0},
    {"Linear Pattern", "PartDesign_LinearPattern", nullptr, 0},
};

constexpr MenuEntry mainMenu[] = {
    {"Fit All", "Std_ViewFitAll", nullptr, 0},
    {"New Sketch", "PartDesign_NewSketch", mainMenuOptions2, 2},
    {"Export", "Std_Export", nullptr, 0},
    {"Measure", "Std_Measure", nullptr, 0},
    {"Pad", "PartDesign_Pad", mainMenuOptions5, 3},
    {"Pocket", "PartDesign_Pocket", mainMenuOptions6, 2},
    {"Pipe", "PartDesign_AdditivePipe", mainMenuOptions7, 4},
    {"Revolve", "PartDesign_Revolution", mainMenuOptions8, 2},
    {"Fillet", "PartDesign_Fillet", mainMenuOptions9, 2},
    {"Thickness", "PartDesign_Thickness", nullptr, 0},
    {"MultiTransform", "PartDesign_MultiTransform", mainMenuOptions11, 3},
};

constexpr MenuEntry sketchMenuOptions2[] = {
    {"External Projection", "Sketcher_Projection", nullptr, 0},
    {"External Intersection", "Sketcher_Intersection", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions3[] = {
    {"Line", "Sketcher_CreateLine", nullptr, 0},
    {"Polyline", "Sketcher_CreatePolyline", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions4[] = {
    {"Rectangle", "Sketcher_CreateRectangle", nullptr, 0},
    {"Centered Rectangle", "Sketcher_CreateRectangle_Center", nullptr, 0},
    {"Rounded Rectangle", "Sketcher_CreateOblong", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions5[] = {
    {"Centered Circle", "Sketcher_CreateCircle", nullptr, 0},
    {"Circle", "Sketcher_Create3PointCircle", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions6[] = {
    {"Arc (3 points)", "Sketcher_Create3PointArc", nullptr, 0},
    {"Arc from Center", "Sketcher_CreateArc", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions9[] = {
    {"Length", "Sketcher_ConstrainDistance", nullptr, 0},
    {"Distance", "Sketcher_ConstrainDistance", nullptr, 0},
    {"Radius", "Sketcher_ConstrainRadius", nullptr, 0},
    {"Diameter", "Sketcher_ConstrainDiameter", nullptr, 0},
    {"Angle", "Sketcher_ConstrainAngle", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions10[] = {
    {"Vert/Horiz", "Sketcher_ConstrainHorVer", nullptr, 0},
    {"Parallel", "Sketcher_ConstrainParallel", nullptr, 0},
    {"Perpendicular", "Sketcher_ConstrainPerpendicular", nullptr, 0},
    {"Tangent", "Sketcher_ConstrainTangent", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions11[] = {
    {"Equal", "Sketcher_ConstrainEqual", nullptr, 0},
    {"Symmetric", "Sketcher_ConstrainSymmetric", nullptr, 0},
};

constexpr MenuEntry sketchMenuOptions12[] = {
    {"Fillet", "Sketcher_CreateFillet", nullptr, 0},
    {"Chamfer", "Sketcher_CreateChamfer", nullptr, 0},
};

constexpr MenuEntry sketchMenu[] = {
    {"Toggle Section View", "Sketcher_ViewSection", nullptr, 0},
    {"External Projection", "Sketcher_Projection", sketchMenuOptions2, 2},
    {"Line", "Sketcher_CreateLine", sketchMenuOptions3, 2},
    {"Rectangle", "Sketcher_CreateRectangle", sketchMenuOptions4, 3},
    {"Centered Circle", "Sketcher_CreateCircle", sketchMenuOptions5, 2},
    {"Arc (3 points)", "Sketcher_Create3PointArc", sketchMenuOptions6, 2},
    {"Slot", "Sketcher_CreateSlot", nullptr, 0},
    {"Construction Geometry", "Sketcher_ToggleConstruction", nullptr, 0},
    {"Dimension", "Sketcher_Dimension", sketchMenuOptions9, 5},
    {"Vert/Horiz", "Sketcher_ConstrainHorVer", sketchMenuOptions10, 4},
    {"Equal", "Sketcher_ConstrainEqual", sketchMenuOptions11, 2},
    {"Fillet", "Sketcher_CreateFillet", sketchMenuOptions12, 2},
};
