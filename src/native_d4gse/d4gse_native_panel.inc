NativePanelLayout native_panel_layout(int width, int height) {
    NativePanelLayout layout;
    layout.w = std::min(1400.0f, static_cast<float>(width - 48));
    layout.h = std::min(780.0f, static_cast<float>(height - 48));
    layout.w = std::max(620.0f, layout.w);
    layout.h = std::max(480.0f, layout.h);
    layout.x = (width - layout.w) * 0.5f;
    layout.y = (height - layout.h) * 0.5f;
    layout.tabs_x = layout.x + 18.0f;
    layout.tabs_y = layout.y + layout.h - 58.0f;
    layout.tab_w = (layout.w - 36.0f) / 7.0f;
    layout.left_x = layout.x + 20.0f;
    layout.left_y = layout.y + 152.0f;
    layout.left_w = (layout.w - 58.0f) * 0.56f;
    layout.right_x = layout.left_x + layout.left_w + 18.0f;
    layout.right_w = layout.x + layout.w - 20.0f - layout.right_x;
    layout.bill_list_x = layout.right_x + 12.0f;
    layout.bill_list_y = layout.left_y + 58.0f;
    layout.bill_row_h = 46.0f;
    layout.bill_list_w = layout.right_w - 24.0f;
    layout.party_list_x = layout.left_x + 12.0f;
    layout.party_list_y = layout.left_y + 48.0f;
    layout.party_row_h = 58.0f;
    layout.party_list_w = layout.left_w - 24.0f;
    layout.action_button_w = std::min(190.0f, layout.right_w * 0.42f);
    layout.action_button_h = 46.0f;
    layout.rule_button_x = layout.right_x + 12.0f;
    layout.rule_button_y = layout.tabs_y - 64.0f;
    layout.vote_button_x = layout.right_x + layout.right_w - layout.action_button_w - 12.0f;
    layout.vote_button_y = layout.rule_button_y;
    layout.close_x = layout.x + layout.w - 52.0f;
    layout.close_y = layout.y + 12.0f;
    return layout;
}

void ensure_native_font() {
    if (g_font_ready || g_font_list_base)
        return;
    HDC dc = wglGetCurrentDC();
    if (!dc)
        return;
    const GLuint base = glGenLists(512);
    if (!base)
        return;
    HFONT font = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FF_DONTCARE, L"Segoe UI");
    HGDIOBJ old_font = font ? SelectObject(dc, font) : nullptr;
    const BOOL created = wglUseFontBitmapsW(dc, 0, 512, base);
    if (old_font)
        SelectObject(dc, old_font);
    if (font)
        DeleteObject(font);
    if (created) {
        g_font_list_base = base;
        g_font_ready = true;
    } else {
        glDeleteLists(base, 512);
    }
}

void native_rect(float x, float y, float w, float h, float r, float g, float b, float a = 1.0f) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

void native_outline(float x, float y, float w, float h, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

std::string shortened(std::string text, size_t maximum) {
    if (text.size() > maximum) {
        text.resize(maximum > 3 ? maximum - 3 : maximum);
        if (maximum > 3)
            text += "...";
    }
    return text;
}

void native_text(float x, float y, const std::string& text, float scale = 1.0f,
    float r = 0.88f, float g = 0.92f, float b = 0.98f) {
    ensure_native_font();
    if (!g_font_list_base)
        return;
    const std::wstring wide = utf8_to_wide(text);
    std::vector<GLushort> glyphs;
    glyphs.reserve(std::min<size_t>(wide.size(), 180));
    for (wchar_t ch : wide) {
        if (glyphs.size() >= 180)
            break;
        glyphs.push_back((ch >= 0 && ch < 512) ? static_cast<GLushort>(ch) : static_cast<GLushort>('?'));
    }
    if (glyphs.empty())
        return;
    glColor3f(r, g, b);
    glPushMatrix();
    glTranslatef(x, y + 18.0f * scale, 0.0f);
    glScalef(scale, scale, 1.0f);
    glRasterPos2f(0.0f, 0.0f);
    glListBase(g_font_list_base);
    glCallLists(static_cast<GLsizei>(glyphs.size()), GL_UNSIGNED_SHORT, glyphs.data());
    glPopMatrix();
}

void native_button(float x, float y, float w, float h, const std::string& label,
    bool active = false, bool enabled = true) {
    const float r = enabled ? (active ? 0.92f : 0.03f) : 0.12f;
    const float g = enabled ? (active ? 0.48f : 0.48f) : 0.16f;
    const float b = enabled ? (active ? 0.02f : 0.68f) : 0.23f;
    native_rect(x, y, w, h, r, g, b, 1.0f);
    native_outline(x, y, w, h, enabled ? 0.15f : 0.24f, enabled ? 0.76f : 0.31f, enabled ? 0.98f : 0.42f);
    native_text(x + 11.0f, y + 11.0f, label, 0.70f,
        enabled ? 1.0f : 0.58f, enabled ? 1.0f : 0.64f, enabled ? 1.0f : 0.72f);
}

std::string rule_name(int index) {
    static const char* names[] = { "SIMPLE", "ABSOLUTE", "TWO THIRDS", "THREE FIFTHS" };
    return names[index % 4];
}

std::string concession_name(int index) {
    static const char* names[] = { "POLICY CONCESSION", "SPENDING PROMISE", "MINISTERIAL PORTFOLIO", "WHIP RELIEF" };
    return names[index % 4];
}

int concession_cost(int index) {
    static const int costs[] = { 15, 18, 20, 10 };
    return costs[index % 4];
}

void draw_native_party_bar(const NativePanelLayout& layout) {
    const float x = layout.left_x + 14.0f;
    const float y = layout.left_y + 40.0f;
    const float w = layout.left_w - 28.0f;
    const float h = 15.0f;
    native_rect(x, y, w, h, 0.08f, 0.13f, 0.20f, 1.0f);
    const int total = std::max(1, g_native_ui_state.total_seats);
    float cursor = x;
    for (const auto& party : g_native_ui_state.parties) {
        const float segment = w * static_cast<float>(std::max(0, party.seats)) / static_cast<float>(total);
        if (segment > 0.0f) {
            native_rect(cursor, y, segment, h, party.r / 255.0f, party.g / 255.0f, party.b / 255.0f, 1.0f);
            cursor += segment;
        }
    }
}

void draw_native_hemicycle(const NativePanelLayout& layout) {
    const auto& state = g_native_ui_state;
    g_seat_hits.clear();
    if (state.total_seats <= 0 || state.parties.empty())
        return;
    const float area_top = layout.left_y + 88.0f;
    const float area_bottom = layout.tabs_y - 132.0f;
    const float available_h = std::max(130.0f, area_bottom - area_top);
    const float center_x = layout.left_x + layout.left_w * 0.50f;
    const float baseline = area_bottom - 12.0f;
    const float radius_max = std::min(layout.left_w * 0.45f, available_h * 0.92f);
    const float radius_min = radius_max * 0.32f;
    const int rows = 8;
    const int per_row = (state.total_seats + rows - 1) / rows;
    std::vector<const NativeParty*> seat_party;
    std::vector<int> seat_mp_index;
    std::map<std::string, std::vector<int>> mp_indices_by_party;
    std::map<std::string, size_t> mp_cursor_by_party;
    for (size_t i = 0; i < state.mps.size(); ++i)
        mp_indices_by_party[state.mps[i].party_id].push_back(static_cast<int>(i));
    seat_party.reserve(state.total_seats);
    seat_mp_index.reserve(state.total_seats);
    for (const auto& party : state.parties) {
        for (int i = 0; i < party.seats && static_cast<int>(seat_party.size()) < state.total_seats; ++i) {
            seat_party.push_back(&party);
            const auto found = mp_indices_by_party.find(party.id);
            if (found != mp_indices_by_party.end() && mp_cursor_by_party[party.id] < found->second.size())
                seat_mp_index.push_back(found->second[mp_cursor_by_party[party.id]++]);
            else
                seat_mp_index.push_back(-1);
        }
    }
    while (static_cast<int>(seat_party.size()) < state.total_seats) {
        seat_party.push_back(&state.parties.back());
        seat_mp_index.push_back(-1);
    }

    glEnable(GL_POINT_SMOOTH);
    glPointSize(5.2f);
    glBegin(GL_POINTS);
    for (int seat = 0; seat < state.total_seats; ++seat) {
        const int row = seat / per_row;
        const int start = row * per_row;
        const int row_count = std::min(per_row, state.total_seats - start);
        if (row >= rows || row_count <= 0)
            continue;
        const int column = seat - start;
        const float angle = 3.14159265f - ((static_cast<float>(column) + 0.5f) / row_count) * 3.14159265f;
        const float radius = radius_min + (radius_max - radius_min) * (static_cast<float>(row) / (rows - 1));
        const NativeParty* party = seat_party[seat];
        const float px = center_x + std::cos(angle) * radius;
        const float py = baseline - std::sin(angle) * radius * 0.78f;
        g_seat_hits.push_back({ px, py, seat < static_cast<int>(seat_mp_index.size()) ? seat_mp_index[seat] : -1 });
        glColor3f(party->r / 255.0f, party->g / 255.0f, party->b / 255.0f);
        glVertex2f(px, py);
    }
    glEnd();
    glDisable(GL_POINT_SMOOTH);

    float legend_x = layout.left_x + 12.0f;
    float legend_y = layout.tabs_y - 112.0f;
    for (const auto& party : state.parties) {
        if (party.seats <= 0)
            continue;
        native_rect(legend_x, legend_y + 6.0f, 10.0f, 10.0f,
            party.r / 255.0f, party.g / 255.0f, party.b / 255.0f, 1.0f);
        const std::string label = shortened(party.name, 18) + " " + std::to_string(party.seats);
        native_text(legend_x + 16.0f, legend_y, label, 0.60f);
        legend_x += std::max(132.0f, static_cast<float>(label.size()) * 5.8f + 42.0f);
        if (legend_x > layout.left_x + layout.left_w - 130.0f) {
            legend_x = layout.left_x + 12.0f;
            legend_y += 24.0f;
        }
        if (legend_y > layout.tabs_y - 58.0f)
            break;
    }
}

void draw_native_party_rows(const NativePanelLayout& layout, bool coalition_tab, bool profile_tab = false) {
    native_text(layout.left_x + 16.0f, layout.left_y + 12.0f,
        coalition_tab ? "COALITION PARTNERS" : (profile_tab ? "LIVE GAME PARTIES" : "PARTY DISCIPLINE / WHIPS"),
        0.76f, 0.97f, 0.61f, 0.12f);
    for (int i = 0; i < static_cast<int>(g_native_ui_state.parties.size()) && i < 8; ++i) {
        const auto& party = g_native_ui_state.parties[i];
        const float row_y = layout.party_list_y + i * layout.party_row_h;
        native_rect(layout.party_list_x, row_y, layout.party_list_w, 48.0f,
            i == g_selected_party_index ? 0.16f : 0.10f, 0.14f, 0.21f, 1.0f);
        native_rect(layout.party_list_x + 10.0f, row_y + 12.0f, 14.0f, 14.0f,
            party.r / 255.0f, party.g / 255.0f, party.b / 255.0f, 1.0f);
        native_text(layout.party_list_x + 34.0f, row_y + 7.0f,
            shortened(party.name, 30) + "  (" + std::to_string(party.seats) + ")", 0.66f);
        const std::string subline = profile_tab
            ? "Voter sample: " + std::to_string(party.profile_sample_size)
            : party.status;
        native_text(layout.party_list_x + 34.0f, row_y + 27.0f, subline, 0.52f, 0.60f, 0.70f, 0.81f);
    }
}

void draw_native_party_profile(const NativePanelLayout& layout, const NativeParty& party) {
    const float x = layout.right_x + 18.0f;
    native_text(x, layout.left_y + 12.0f, shortened(party.name, 38), 0.96f);
    native_text(x, layout.left_y + 43.0f,
        party.ideology_label.empty() ? "No live voter profile" : shortened(party.ideology_label, 44),
        0.70f, 0.18f, 0.82f, 0.91f);
    native_text(x, layout.left_y + 70.0f,
        "Current game voters in sample: " + std::to_string(party.profile_sample_size), 0.60f, 0.65f, 0.73f, 0.84f);
    native_text(x, layout.left_y + 94.0f, shortened(party.description, 52), 0.56f, 0.76f, 0.81f, 0.88f);
    native_text(x, layout.left_y + 126.0f, "AVERAGE IDEOLOGY FROM THE SAVE", 0.62f, 0.97f, 0.61f, 0.12f);

    const float label_w = 124.0f;
    const float bar_x = x + label_w;
    const float bar_w = std::max(72.0f, layout.right_w - label_w - 76.0f);
    const std::vector<std::string> axes = {
        "Nationalism", "Liberalism", "FiscalConservatism", "Socialism", "LawAndOrder", "Environmentalism"
    };
    for (size_t i = 0; i < axes.size(); ++i) {
        const float row_y = layout.left_y + 153.0f + static_cast<float>(i) * 31.0f;
        const auto found = party.ideology.find(axes[i]);
        const float value = found == party.ideology.end() ? 0.0f : std::max(-1.0f, std::min(1.0f, found->second));
        native_text(x, row_y, shortened(axes[i], 18), 0.55f, 0.73f, 0.79f, 0.88f);
        native_rect(bar_x, row_y + 6.0f, bar_w, 7.0f, 0.10f, 0.14f, 0.21f, 1.0f);
        native_rect(bar_x + bar_w * 0.5f - 1.0f, row_y + 3.0f, 2.0f, 13.0f, 0.52f, 0.60f, 0.71f, 1.0f);
        const float end_x = bar_x + bar_w * (0.5f + value * 0.5f);
        native_rect(std::min(bar_x + bar_w * 0.5f, end_x), row_y + 5.0f,
            std::max(2.0f, std::fabs(end_x - (bar_x + bar_w * 0.5f))), 9.0f,
            value >= 0.0f ? 0.12f : 0.94f, value >= 0.0f ? 0.78f : 0.30f, 0.32f, 1.0f);
        char value_text[20] = {};
        sprintf_s(value_text, "%+.2f", value);
        native_text(bar_x + bar_w + 8.0f, row_y, value_text, 0.56f);
    }

    native_text(x, layout.left_y + 351.0f, "VOTER GROUP AFFINITY (LIVE SAMPLE)", 0.62f, 0.97f, 0.61f, 0.12f);
    std::vector<std::pair<std::string, float>> groups(party.voter_groups.begin(), party.voter_groups.end());
    std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second)
            return a.second > b.second;
        return a.first < b.first;
    });
    if (groups.empty()) {
        native_text(x, layout.left_y + 380.0f, "No voter group data in this save sample.", 0.59f);
    } else {
        const int count = std::min(6, static_cast<int>(groups.size()));
        for (int i = 0; i < count; ++i) {
            const float row_y = layout.left_y + 379.0f + i * 24.0f;
            native_text(x, row_y, shortened(groups[i].first, 28), 0.56f);
            char value_text[20] = {};
            sprintf_s(value_text, "%+.2f", groups[i].second);
            native_text(x + 204.0f, row_y, value_text, 0.56f,
                groups[i].second >= 0.0f ? 0.12f : 0.94f, groups[i].second >= 0.0f ? 0.78f : 0.30f, 0.32f);
        }
    }
}

void draw_native_panel(int width, int height) {
    refresh_native_ui_state();
    const NativePanelLayout layout = native_panel_layout(width, height);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    GLint old_matrix_mode = GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE, &old_matrix_mode);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, width, height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    native_rect(0, 0, static_cast<float>(width), static_cast<float>(height), 0.01f, 0.02f, 0.04f, 0.74f);
    native_rect(layout.x, layout.y, layout.w, layout.h, 0.055f, 0.075f, 0.12f, 0.99f);
    native_outline(layout.x, layout.y, layout.w, layout.h, 0.15f, 0.31f, 0.43f);
    native_rect(layout.x, layout.y, layout.w, 54.0f, 0.10f, 0.14f, 0.22f, 1.0f);
    native_text(layout.x + 22.0f, layout.y + 14.0f, "DEMOCRACY 4  /  PARLIAMENT", 1.02f, 1.0f, 0.65f, 0.12f);
    native_text(layout.x + 390.0f, layout.y + 16.0f,
        g_native_ui_state.pending_count > 0 ? "LEGISLATIVE DIVISION IN PROGRESS" : "PARLIAMENT OVERVIEW",
        0.70f, 0.80f, 0.89f, 0.96f);
    native_button(layout.close_x - 82.0f, layout.close_y, 72.0f, 30.0f, "SYNC", false, !g_native_action_pending);
    native_button(layout.close_x, layout.close_y, 34.0f, 30.0f, "X");

    const float metric_y = layout.y + 70.0f;
    const float metric_w = (layout.w - 52.0f) / 4.0f;
    const std::string metric_labels[4] = { "COUNTRY / TURN", "SEATS", "GOVERNMENT", "POLITICAL CAPITAL" };
    const std::string metric_values[4] = {
        shortened(g_native_ui_state.country, 24) + " / " + std::to_string(g_native_ui_state.turn),
        std::to_string(g_native_ui_state.total_seats) + " TOTAL",
        std::to_string(g_native_ui_state.government_seats) + " / " + std::to_string(g_native_ui_state.total_seats),
        std::to_string(g_native_ui_state.political_capital) + " PC",
    };
    for (int i = 0; i < 4; ++i) {
        const float mx = layout.x + 16.0f + i * (metric_w + 4.0f);
        native_rect(mx, metric_y, metric_w, 64.0f, 0.09f, 0.12f, 0.19f, 1.0f);
        native_text(mx + 12.0f, metric_y + 8.0f, metric_labels[i], 0.58f, 0.53f, 0.65f, 0.78f);
        native_text(mx + 12.0f, metric_y + 31.0f, metric_values[i], 0.78f, 0.96f, 0.97f, 1.0f);
    }

    const float pane_h = layout.tabs_y - layout.left_y - 14.0f;
    native_rect(layout.left_x, layout.left_y, layout.left_w, pane_h, 0.075f, 0.10f, 0.16f, 1.0f);
    native_rect(layout.right_x, layout.left_y, layout.right_w, pane_h, 0.075f, 0.10f, 0.16f, 1.0f);
    native_outline(layout.left_x, layout.left_y, layout.left_w, pane_h, 0.16f, 0.23f, 0.32f);
    native_outline(layout.right_x, layout.left_y, layout.right_w, pane_h, 0.16f, 0.23f, 0.32f);

    if (g_native_tab == 0) {
        native_text(layout.left_x + 16.0f, layout.left_y + 12.0f, "CHAMBER SEATS", 0.76f, 0.97f, 0.61f, 0.12f);
        draw_native_party_bar(layout);
        native_text(layout.left_x + 14.0f, layout.left_y + 63.0f,
            std::to_string(g_native_ui_state.government_seats) + " GOVERNMENT  /  " +
            std::to_string(g_native_ui_state.opposition_seats) + " OPPOSITION", 0.60f, 0.68f, 0.79f, 0.90f);
        draw_native_hemicycle(layout);
        native_text(layout.right_x + 14.0f, layout.left_y + 12.0f, "BILL QUEUE", 0.76f, 0.97f, 0.61f, 0.12f);
        if (g_native_ui_state.pending_count <= 0) {
            native_text(layout.right_x + 18.0f, layout.left_y + 92.0f,
                "No policy is waiting for a parliamentary vote.", 0.66f);
        } else {
            const int count = std::min(g_native_ui_state.pending_count, 6);
            for (int i = 0; i < count && i < static_cast<int>(g_native_ui_state.bills.size()); ++i) {
                const float row_y = layout.bill_list_y + i * layout.bill_row_h;
                native_rect(layout.bill_list_x, row_y, layout.bill_list_w, 40.0f,
                    i == g_selected_bill_index ? 0.16f : 0.10f,
                    i == g_selected_bill_index ? 0.24f : 0.14f,
                    i == g_selected_bill_index ? 0.34f : 0.21f, 1.0f);
                native_outline(layout.bill_list_x, row_y, layout.bill_list_w, 40.0f,
                    i == g_selected_bill_index ? 0.07f : 0.18f,
                    i == g_selected_bill_index ? 0.61f : 0.25f,
                    i == g_selected_bill_index ? 0.85f : 0.34f);
                native_text(layout.bill_list_x + 10.0f, row_y + 8.0f,
                    shortened(g_native_ui_state.bills[i].title, 56), 0.62f);
            }
            if (g_selected_bill_index < static_cast<int>(g_native_ui_state.bills.size())) {
                const auto& bill = g_native_ui_state.bills[g_selected_bill_index];
                const float detail_y = layout.bill_list_y + count * layout.bill_row_h + 8.0f;
                native_text(layout.bill_list_x + 4.0f, detail_y, "PROPOSAL DETAILS", 0.60f, 0.48f, 0.62f, 0.76f);
                native_text(layout.bill_list_x + 4.0f, detail_y + 23.0f,
                    shortened(bill.policy_id.empty() ? bill.id : bill.policy_id, 36) + "  " +
                    std::to_string(static_cast<int>(bill.current * 100.0f)) + "% -> " +
                    std::to_string(static_cast<int>(bill.target * 100.0f)) + "%", 0.68f);
                native_text(layout.bill_list_x + 4.0f, detail_y + 46.0f,
                    "Implementation rate " + std::to_string(static_cast<int>(bill.implementation_rate * 100.0f)) +
                    "%  |  Cost " + std::to_string(bill.political_capital_cost) + " PC", 0.57f, 0.68f, 0.78f, 0.88f);
            }
        }
        native_button(layout.rule_button_x, layout.rule_button_y, layout.action_button_w, layout.action_button_h,
            "MAJORITY: " + rule_name(g_rule_index), false, g_native_ui_state.pending_count > 0);
        native_button(layout.vote_button_x, layout.vote_button_y, layout.action_button_w, layout.action_button_h,
            g_native_action_pending ? "VOTE SENDING..." : "START PARLIAMENT VOTE", true,
            g_native_ui_state.pending_count > 0 && !g_native_action_pending);
        if (g_native_ui_state.has_result)
            native_text(layout.right_x + 14.0f, layout.rule_button_y - 28.0f,
                std::string("LAST RESULT: ") + (g_native_ui_state.result_passed ? "PASSED" : "REJECTED") +
                "  " + std::to_string(g_native_ui_state.for_votes) + " FOR / " +
                std::to_string(g_native_ui_state.against_votes) + " AGAINST", 0.58f,
                g_native_ui_state.result_passed ? 0.12f : 1.0f,
                g_native_ui_state.result_passed ? 0.82f : 0.30f, 0.43f);
    } else if (g_native_tab == 1 || g_native_tab == 2 || g_native_tab == 4) {
        draw_native_party_rows(layout, g_native_tab == 2, g_native_tab == 4);
        if (!g_native_ui_state.parties.empty()) {
            const auto& party = g_native_ui_state.parties[g_selected_party_index];
            if (g_native_tab == 4) {
                draw_native_party_profile(layout, party);
            } else if (g_native_tab == 1) {
                const bool government = party.status == "GOVERNMENT_LEAD" || party.status == "COALITION_PARTNER";
                native_text(layout.right_x + 18.0f, layout.left_y + 54.0f, shortened(party.name, 32), 0.96f);
                native_text(layout.right_x + 18.0f, layout.left_y + 100.0f, "Discipline: " + party.whip, 0.74f);
                native_text(layout.right_x + 18.0f, layout.left_y + 132.0f,
                    "Authority: " + std::to_string(static_cast<int>(party.whip_authority * 100.0f)) + "%", 0.68f);
                native_button(layout.right_x + 18.0f, layout.rule_button_y, layout.action_button_w, 44.0f,
                    "CYCLE PARTY WHIP", false, government && !g_native_action_pending);
                native_text(layout.right_x + 18.0f, layout.rule_button_y - 38.0f,
                    government ? "Applies to governing parties." : "Only governing parties can be managed.", 0.60f,
                    0.64f, 0.73f, 0.84f);
            } else {
                const bool partner = party.status == "COALITION_PARTNER";
                const bool opposition = party.status == "OPPOSITION" || party.status == "CROSSBENCH";
                native_text(layout.right_x + 18.0f, layout.left_y + 54.0f, shortened(party.name, 32), 0.96f);
                native_text(layout.right_x + 18.0f, layout.left_y + 96.0f,
                    "Government: " + std::to_string(g_native_ui_state.government_seats) + " / " +
                    std::to_string(g_native_ui_state.total_seats) + " seats", 0.70f);
                native_text(layout.right_x + 18.0f, layout.left_y + 130.0f,
                    "Majority threshold: " + std::to_string(g_native_ui_state.total_seats / 2 + 1), 0.67f);
                native_button(layout.right_x + 18.0f, layout.rule_button_y, layout.action_button_w, 44.0f,
                    partner ? "BREAK COALITION PACT" : "OFFER COALITION PACT", false,
                    (partner || opposition) && !g_native_action_pending);
            }
        }
    } else if (g_native_tab == 5) {
        native_text(layout.left_x + 16.0f, layout.left_y + 12.0f, "PARLIAMENT MEMBERS", 0.76f, 0.97f, 0.61f, 0.12f);
        native_text(layout.left_x + 16.0f, layout.left_y + 35.0f,
            "Generated from live voter profiles; click a seat in the chamber to inspect it.", 0.56f, 0.66f, 0.75f, 0.86f);
        const int first_member = g_member_page * 8;
        for (int row = 0; row < 8 && first_member + row < static_cast<int>(g_native_ui_state.mps.size()); ++row) {
            const int index = first_member + row;
            const auto& member = g_native_ui_state.mps[index];
            const float row_y = layout.party_list_y + row * layout.party_row_h;
            const auto party = std::find_if(g_native_ui_state.parties.begin(), g_native_ui_state.parties.end(), [&](const NativeParty& item) {
                return item.id == member.party_id;
            });
            native_rect(layout.party_list_x, row_y, layout.party_list_w, 48.0f,
                index == g_selected_mp_index ? 0.16f : 0.10f, 0.14f, 0.21f, 1.0f);
            if (party != g_native_ui_state.parties.end())
                native_rect(layout.party_list_x + 10.0f, row_y + 12.0f, 14.0f, 14.0f,
                    party->r / 255.0f, party->g / 255.0f, party->b / 255.0f, 1.0f);
            native_text(layout.party_list_x + 34.0f, row_y + 7.0f,
                shortened(member.name, 28) + (member.is_minister ? "  [MINISTER]" : ""), 0.62f);
            native_text(layout.party_list_x + 34.0f, row_y + 27.0f,
                shortened((party != g_native_ui_state.parties.end() ? party->name : member.party_id) + " / " + member.faction_id, 48),
                0.51f, 0.60f, 0.70f, 0.81f);
        }
        native_button(layout.left_x + 12.0f, layout.rule_button_y, layout.left_w - 24.0f, 44.0f,
            "NEXT / FIRST MEMBERS", false, !g_native_ui_state.mps.empty());
        if (g_native_ui_state.mps.empty()) {
            native_text(layout.right_x + 18.0f, layout.left_y + 70.0f, "No parliamentary seats are available.", 0.68f);
        } else {
            const auto& member = g_native_ui_state.mps[g_selected_mp_index];
            const auto party = std::find_if(g_native_ui_state.parties.begin(), g_native_ui_state.parties.end(), [&](const NativeParty& item) {
                return item.id == member.party_id;
            });
            native_text(layout.right_x + 18.0f, layout.left_y + 18.0f, shortened(member.name, 40), 0.96f);
            native_text(layout.right_x + 18.0f, layout.left_y + 58.0f,
                "Party: " + shortened(party != g_native_ui_state.parties.end() ? party->name : member.party_id, 34), 0.68f);
            native_text(layout.right_x + 18.0f, layout.left_y + 92.0f,
                "Caucus: " + shortened(member.faction_id, 38), 0.64f);
            native_text(layout.right_x + 18.0f, layout.left_y + 124.0f,
                "Constituency: " + shortened(member.constituency, 36), 0.62f);
            native_text(layout.right_x + 18.0f, layout.left_y + 156.0f,
                "Voter loyalty: " + std::to_string(static_cast<int>(member.loyalty * 100.0f)) + "%", 0.68f);
            native_text(layout.right_x + 18.0f, layout.left_y + 190.0f,
                member.is_minister ? "Cabinet portfolio: " + shortened(member.portfolio, 32) : "Backbench member", 0.64f,
                0.96f, 0.71f, 0.19f);
            if (party != g_native_ui_state.parties.end()) {
                native_text(layout.right_x + 18.0f, layout.left_y + 242.0f,
                    "Party profile from " + std::to_string(party->profile_sample_size) + " voters:", 0.60f, 0.66f, 0.75f, 0.86f);
                native_text(layout.right_x + 18.0f, layout.left_y + 272.0f,
                    shortened(party->ideology_label, 42), 0.68f, 0.18f, 0.82f, 0.91f);
                int row = 0;
                for (const auto& axis : { "Socialism", "Liberalism", "FiscalConservatism", "Nationalism" }) {
                    const auto found = party->ideology.find(axis);
                    if (found == party->ideology.end())
                        continue;
                    native_text(layout.right_x + 18.0f, layout.left_y + 310.0f + row * 27.0f,
                        std::string(axis) + ": " + std::to_string(found->second), 0.58f);
                    ++row;
                }
            }
        }
    } else if (g_native_tab == 6) {
        const bool has_targets = !g_native_ui_state.targets.empty();
        native_text(layout.left_x + 16.0f, layout.left_y + 12.0f, "NEGOTIATION OFFER", 0.76f, 0.97f, 0.61f, 0.12f);
        native_text(layout.left_x + 18.0f, layout.left_y + 49.0f, "TARGET", 0.58f, 0.63f, 0.72f, 0.84f);
        const NativeTarget* target = has_targets ? &g_native_ui_state.targets[g_selected_target_index] : nullptr;
        native_button(layout.left_x + 14.0f, layout.left_y + 70.0f, layout.left_w - 28.0f, 42.0f,
            target ? target->type + ": " + shortened(target->name, 46) : "NO NEGOTIATION TARGETS",
            false, has_targets && !g_native_action_pending);
        native_text(layout.left_x + 18.0f, layout.left_y + 128.0f, "CONCESSION", 0.58f, 0.63f, 0.72f, 0.84f);
        native_button(layout.left_x + 14.0f, layout.left_y + 149.0f, layout.left_w - 28.0f, 42.0f,
            concession_name(g_concession_index) + "  |  " + std::to_string(concession_cost(g_concession_index)) + " PC",
            false, !g_native_action_pending);
        native_text(layout.left_x + 18.0f, layout.left_y + 210.0f,
            "GENEROSITY: " + std::to_string(static_cast<int>(g_offer_value * 100.0f)) + "%", 0.62f);
        const float value_button_w = std::min(90.0f, (layout.left_w - 42.0f) * 0.5f);
        native_button(layout.left_x + 14.0f, layout.left_y + 234.0f, value_button_w, 38.0f,
            "LESS", false, g_offer_value > 0.1f && !g_native_action_pending);
        native_button(layout.left_x + 24.0f + value_button_w, layout.left_y + 234.0f, value_button_w, 38.0f,
            "MORE", false, g_offer_value < 1.0f && !g_native_action_pending);
        native_text(layout.left_x + 18.0f, layout.left_y + 292.0f,
            "Deal strength and political capital cost are sent to the live parliament engine.", 0.58f, 0.65f, 0.73f, 0.84f);
        native_button(layout.left_x + 14.0f, layout.rule_button_y, layout.left_w - 28.0f, 44.0f,
            "OFFER TO SELECTED TARGET", true,
            has_targets && g_native_ui_state.pending_count > 0 && !g_native_action_pending);

        native_text(layout.right_x + 16.0f, layout.left_y + 12.0f, "SUGGESTED DEALS", 0.76f, 0.97f, 0.61f, 0.12f);
        native_button(layout.right_x + 12.0f, layout.left_y + 42.0f, layout.right_w - 24.0f, 40.0f,
            "LOAD LIVE SUGGESTIONS", false, g_native_ui_state.pending_count > 0 && !g_native_action_pending);
        if (g_native_ui_state.suggestions.empty()) {
            native_text(layout.right_x + 18.0f, layout.left_y + 106.0f,
                "Load suggestions for the current bill.", 0.62f);
        } else {
            const int count = std::min(5, static_cast<int>(g_native_ui_state.suggestions.size()));
            for (int i = 0; i < count; ++i) {
                const float row_y = layout.left_y + 94.0f + i * 58.0f;
                const auto& suggestion = g_native_ui_state.suggestions[i];
                native_rect(layout.right_x + 12.0f, row_y, layout.right_w - 24.0f, 52.0f,
                    i == g_selected_suggestion_index ? 0.16f : 0.10f,
                    i == g_selected_suggestion_index ? 0.24f : 0.14f,
                    i == g_selected_suggestion_index ? 0.34f : 0.21f, 1.0f);
                native_text(layout.right_x + 20.0f, row_y + 4.0f,
                    shortened(suggestion.target_name, 42) + "  /  " + suggestion.concession_type, 0.59f);
                native_text(layout.right_x + 20.0f, row_y + 26.0f,
                    shortened(suggestion.description, 60) + "  (-" + std::to_string(suggestion.cost_pc) + " PC)",
                    0.53f, 0.66f, 0.75f, 0.86f);
            }
        }
        native_button(layout.right_x + 12.0f, layout.rule_button_y, layout.right_w - 24.0f, 44.0f,
            "OFFER SELECTED SUGGESTION", false,
            !g_native_ui_state.suggestions.empty() && g_native_ui_state.pending_count > 0 && !g_native_action_pending);
    } else {
        native_text(layout.left_x + 16.0f, layout.left_y + 12.0f, "RECENT DIVISIONS", 0.76f, 0.97f, 0.61f, 0.12f);
        if (g_native_ui_state.history.empty()) {
            native_text(layout.left_x + 20.0f, layout.left_y + 68.0f, "No parliamentary votes have been recorded yet.", 0.70f);
        } else {
            float row_y = layout.left_y + 54.0f;
            for (const auto& entry : g_native_ui_state.history) {
                native_rect(layout.left_x + 12.0f, row_y, layout.left_w - 24.0f, 48.0f, 0.10f, 0.14f, 0.21f, 1.0f);
                native_text(layout.left_x + 24.0f, row_y + 5.0f, shortened(entry.id, 48), 0.65f);
                native_text(layout.left_x + 24.0f, row_y + 25.0f,
                    std::string(entry.passed ? "PASSED  " : "REJECTED  ") +
                    std::to_string(entry.for_votes) + " FOR / " + std::to_string(entry.against_votes) +
                    " AGAINST / " + std::to_string(entry.abstain_votes) + " ABSTAIN  |  " + entry.rule,
                    0.55f, entry.passed ? 0.15f : 1.0f, entry.passed ? 0.83f : 0.35f, 0.45f);
                row_y += 55.0f;
            }
        }
    }

    if (!g_native_action_message.empty())
        native_text(layout.x + 24.0f, layout.tabs_y - 32.0f, shortened(g_native_action_message, 100), 0.55f, 0.66f, 0.82f, 0.94f);
    const char* tabs[] = { "LEGISLATION", "PARTY WHIPS", "COALITION", "HISTORY", "PARTY PROFILES", "MEMBERS", "DEALS" };
    for (int i = 0; i < 7; ++i)
        native_button(layout.tabs_x + i * layout.tab_w, layout.tabs_y, layout.tab_w - 4.0f, 42.0f,
            tabs[i], i == g_native_tab, true);

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(old_matrix_mode);
    glPopAttrib();
}

bool point_in_rect(int x, int y, float left, float top, float width, float height) {
    return x >= left && y >= top && x <= left + width && y <= top + height;
}

void handle_native_panel_click(int x, int y, int width, int height) {
    const NativePanelLayout layout = native_panel_layout(width, height);
    if (point_in_rect(x, y, layout.close_x - 82.0f, layout.close_y, 72.0f, 30.0f)) {
        send_native_command("refresh");
        return;
    }
    if (point_in_rect(x, y, layout.close_x, layout.close_y, 34.0f, 30.0f)) {
        InterlockedExchange(&g_panel_open, 0);
        return;
    }
    if (point_in_rect(x, y, layout.tabs_x, layout.tabs_y, layout.w - 36.0f, 42.0f)) {
        const int selected = static_cast<int>((x - layout.tabs_x) / layout.tab_w);
        g_native_tab = std::max(0, std::min(6, selected));
        return;
    }
    if (g_native_tab == 0) {
        for (const auto& hit : g_seat_hits) {
            if (hit.mp_index >= 0 && std::fabs(static_cast<float>(x) - hit.x) <= 9.0f &&
                std::fabs(static_cast<float>(y) - hit.y) <= 9.0f) {
                g_selected_mp_index = hit.mp_index;
                g_member_page = hit.mp_index / 8;
                g_native_tab = 5;
                return;
            }
        }
        const int count = std::min(g_native_ui_state.pending_count, 6);
        for (int i = 0; i < count && i < static_cast<int>(g_native_ui_state.bills.size()); ++i) {
            const float row_y = layout.bill_list_y + i * layout.bill_row_h;
            if (point_in_rect(x, y, layout.bill_list_x, row_y, layout.bill_list_w, 40.0f)) {
                g_selected_bill_index = i;
                send_native_command("select_bill", {{"bill_id", g_native_ui_state.bills[i].id}});
                return;
            }
        }
        if (g_native_ui_state.pending_count > 0 &&
            point_in_rect(x, y, layout.rule_button_x, layout.rule_button_y, layout.action_button_w, layout.action_button_h)) {
            g_rule_index = (g_rule_index + 1) % 4;
            return;
        }
        if (g_native_ui_state.pending_count > 0 && !g_native_ui_state.bills.empty() &&
            point_in_rect(x, y, layout.vote_button_x, layout.vote_button_y, layout.action_button_w, layout.action_button_h)) {
            const int index = std::min(g_selected_bill_index, g_native_ui_state.pending_count - 1);
            static const char* rules[] = { "SIMPLE", "ABSOLUTE", "TWO_THIRDS", "THREE_FIFTHS" };
            send_native_command("vote", {{"bill_id", g_native_ui_state.bills[index].id},
                {"voting_rule", rules[g_rule_index % 4]}});
        }
    } else if (g_native_tab == 1 || g_native_tab == 2 || g_native_tab == 4) {
        for (int i = 0; i < static_cast<int>(g_native_ui_state.parties.size()) && i < 8; ++i) {
            const float row_y = layout.party_list_y + i * layout.party_row_h;
            if (point_in_rect(x, y, layout.party_list_x, row_y, layout.party_list_w, 48.0f)) {
                g_selected_party_index = i;
                return;
            }
        }
        if (g_native_tab != 4 && !g_native_ui_state.parties.empty() && !g_native_action_pending &&
            point_in_rect(x, y, layout.right_x + 18.0f, layout.rule_button_y, layout.action_button_w, 44.0f)) {
            const NativeParty& party = g_native_ui_state.parties[g_selected_party_index];
            if (g_native_tab == 1) {
                const std::string level = party.whip == "THREE_LINE" ? "TWO_LINE" :
                    (party.whip == "TWO_LINE" ? "ONE_LINE" : "THREE_LINE");
                send_native_command("whip", {{"party_id", party.id}, {"whip_level", level},
                    {"whip_authority", std::to_string(party.whip_authority)}});
            } else if (party.status == "COALITION_PARTNER") {
                send_native_command("coalition_break", {{"party_id", party.id}});
            } else if (party.status == "OPPOSITION" || party.status == "CROSSBENCH") {
                send_native_command("coalition_form", {{"party_id", party.id}});
            }
        }
    } else if (g_native_tab == 5) {
        const int first_member = g_member_page * 8;
        for (int row = 0; row < 8 && first_member + row < static_cast<int>(g_native_ui_state.mps.size()); ++row) {
            const float row_y = layout.party_list_y + row * layout.party_row_h;
            if (point_in_rect(x, y, layout.party_list_x, row_y, layout.party_list_w, 48.0f)) {
                g_selected_mp_index = first_member + row;
                return;
            }
        }
        if (point_in_rect(x, y, layout.left_x + 12.0f, layout.rule_button_y, layout.left_w - 24.0f, 44.0f) &&
            !g_native_ui_state.mps.empty()) {
            const int pages = (static_cast<int>(g_native_ui_state.mps.size()) + 7) / 8;
            g_member_page = (g_member_page + 1) % pages;
            g_selected_mp_index = g_member_page * 8;
            return;
        }
    } else if (g_native_tab == 6) {
        if (point_in_rect(x, y, layout.left_x + 14.0f, layout.left_y + 70.0f, layout.left_w - 28.0f, 42.0f) &&
            !g_native_ui_state.targets.empty()) {
            g_selected_target_index = (g_selected_target_index + 1) % static_cast<int>(g_native_ui_state.targets.size());
            return;
        }
        if (point_in_rect(x, y, layout.left_x + 14.0f, layout.left_y + 149.0f, layout.left_w - 28.0f, 42.0f)) {
            g_concession_index = (g_concession_index + 1) % 4;
            return;
        }
        const float value_button_w = std::min(90.0f, (layout.left_w - 42.0f) * 0.5f);
        if (point_in_rect(x, y, layout.left_x + 14.0f, layout.left_y + 234.0f, value_button_w, 38.0f)) {
            g_offer_value = std::max(0.1f, g_offer_value - 0.1f);
            return;
        }
        if (point_in_rect(x, y, layout.left_x + 24.0f + value_button_w, layout.left_y + 234.0f, value_button_w, 38.0f)) {
            g_offer_value = std::min(1.0f, g_offer_value + 0.1f);
            return;
        }
        if (point_in_rect(x, y, layout.right_x + 12.0f, layout.left_y + 42.0f, layout.right_w - 24.0f, 40.0f)) {
            send_native_command("suggestions");
            return;
        }
        for (int i = 0; i < static_cast<int>(g_native_ui_state.suggestions.size()) && i < 5; ++i) {
            const float row_y = layout.left_y + 94.0f + i * 58.0f;
            if (point_in_rect(x, y, layout.right_x + 12.0f, row_y, layout.right_w - 24.0f, 52.0f)) {
                g_selected_suggestion_index = i;
                return;
            }
        }
        if (!g_native_action_pending && g_native_ui_state.pending_count > 0 &&
            point_in_rect(x, y, layout.left_x + 14.0f, layout.rule_button_y, layout.left_w - 28.0f, 44.0f) &&
            !g_native_ui_state.targets.empty()) {
            const auto& target = g_native_ui_state.targets[g_selected_target_index];
            static const char* concession_types[] = {
                "POLICY_CONCESSION", "SPENDING_PROMISE", "MINISTERIAL_PORTFOLIO", "WHIP_RELIEF"
            };
            send_native_command("negotiate", {
                {"target_type", target.type}, {"target_id", target.id}, {"target_name", target.name},
                {"concession_type", concession_types[g_concession_index % 4]},
                {"description", "Concession from the in-game parliament panel"},
                {"cost_pc", std::to_string(concession_cost(g_concession_index))},
                {"value", std::to_string(g_offer_value)},
            });
            return;
        }
        if (!g_native_action_pending && g_native_ui_state.pending_count > 0 &&
            !g_native_ui_state.suggestions.empty() &&
            point_in_rect(x, y, layout.right_x + 12.0f, layout.rule_button_y, layout.right_w - 24.0f, 44.0f)) {
            const int index = std::min(g_selected_suggestion_index, static_cast<int>(g_native_ui_state.suggestions.size()) - 1);
            send_native_command("offer_suggestion", {{"offer_id", g_native_ui_state.suggestions[index].offer_id}});
            return;
        }
    }
}
