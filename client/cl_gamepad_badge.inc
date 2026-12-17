/* Active controller bindings on the authored icons. Keep the lower right clear for stock and charge counts. */
static cstring_t const pad_labels[][2] = {
    { "A", "X" }, { "B", "O" }, { "X", "Sq" }, { "Y", "Tri" },
    { "LB", "L1" }, { "RB", "R1" }, { "Menu", "Opt" }, { "View", "Share" },
    { "LS", "L3" }, { "RS", "R3" }, { "", "" }, { "", "" }, { "", "" }, { "", "" },
    { "LT", "L2" }, { "RT", "R2" },
};
static color32_t const pad_face_colors[] = {
    { 151, 244, 98, 255 }, { 255, 104, 84, 255 }, { 108, 186, 255, 255 }, { 255, 220, 82, 255 },
};

/* Use one continuous cross with a longer, bright arm so direction survives small screens and missing arrow glyphs. */
static void SCR_GamepadDpadBadge(rect_t box, int direction) {
    static int const arms[][2] = { {0,-1}, {0,1}, {-1,0}, {1,0} };
    float const step = box.h * 0.25f;
    float const x = box.x + box.w * 0.5f, y = box.y + box.h * 0.5f;
    color32_t const dim = MAKE(color32_t, 115, 104, 85, 255);
    rect_t cross = { x - 1.5f * step, y - 0.5f * step, 3 * step, step };
    re.DrawFill(&cross, dim);
    cross = (rect_t){ x - 0.5f * step, y - 1.5f * step, step, 3 * step };
    re.DrawFill(&cross, dim);
    float const dx = arms[direction][0] * step, dy = arms[direction][1] * step;
    rect_t cap = { x + dx - step * 0.75f, y + dy - step * 0.75f, step * 1.5f, step * 1.5f };
    re.DrawFill(&cap, COLOR32_WHITE);
}

/* Use the active device and live key table. The badge has no hitbox and never issues a command. */
static void SCR_GamepadBadge(uiFrame_t const *frame, rect_t const *screen) {
    bool sony;
    if (layout_current_window || layout_current_layer != LAYER_COMMANDBAR || !SCR_LayoutFrameHasClickCommand(frame)) return;
    int const slot = UI_CommandSlot(frame);
    keyCode_t const key = slot ? CL_GamepadSlotKey(slot, &sony) : 0;
    if (!key) return;
    static cstring_t const paddles[] = { "P1", "P2", "P3", "P4" };
    cstring_t const label = Key_IsPaddle(key) ? paddles[key - K_JOY_PADDLE1] : pad_labels[key - K_JOY_A][sony];
    float const h = screen->h * 0.41f, w = h * MAX(1.0f, 0.52f * strlen(label) + 0.32f);
    rect_t box = { screen->x, screen->y + screen->h - h, w, h };
    re.DrawFill(&box, MAKE(color32_t, 178, 149, 91, 255));
    box = Rect_inset(&box, h * 0.06f);
    re.DrawFill(&box, MAKE(color32_t, 13, 13, 16, 255));
    if (key >= K_JOY_DPUP && key <= K_JOY_DPRIGHT) {
        SCR_GamepadDpadBadge(box, key - K_JOY_DPUP);
        return;
    }
    font_t const *font = SCR_LocalNotificationFont();
    if (!font) return;
    bool const face = !sony && key >= K_JOY_A && key <= K_JOY_Y;
    color32_t const ink = face ? pad_face_colors[key - K_JOY_A] : COLOR32_WHITE;
    drawText_t text = { .font = font, .text = label, .rect = box, .textWidth = box.w, .color = ink,
        .halign = FONT_JUSTIFYCENTER, .valign = FONT_JUSTIFYMIDDLE };
    re.DrawText(&text);
}
