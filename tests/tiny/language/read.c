/* The reader of the tiny language. A line is one phrase: each word the file sees is tried, in the order they are defined, and
 * its places are read the same way. Those that start with a word of their own come before those that start with a place. */

static Node *node_of(What what, int length, int from, int to) {
    Node *node = take(sizeof *node);
    *node = (Node){.what = what, .length = length, .id = node_numbered(), .from = from, .to = to, .at = take((length + 1) * sizeof(Node *))};
    return node;
}

/* the words written in the body of a `word` */
static void nested_found(List *lines, bool inside) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        const bool word = !strncmp(line->text, "word ", 5);
        line->nested = inside && (word || !strncmp(line->text, "native ", 7));
        if (word) nested_found(&line->below, true);
    }
}

/* ---- names */
static Global *shared_named(const Program *program, const Source *source, const char *name) {
    for (size_t i = 0; i < program->globals.length; i++) {
        Global *global = program->globals.at[i];
        if (global->home == source && !strcmp(global->name, name)) return global;
    }
    for (size_t i = 0; i < source->takes.length; i++) {
        const Take *taken = source->takes.at[i];
        if (!strcmp(taken->name, name)) return taken->global;
    }
    return NULL;
}
/* the number of a name, which it gets now when it is SET here; -1 for none */
static int name_number(const Program *program, const Line *line, Scope *scope, const char *name, bool set) {
    Global *global = shared_named(program, line->source, name);
    for (size_t i = 0; i < scope->names.length; i++)
        if (!strcmp(scope->names.at[i], name) && ((int)i < scope->parameters || global_of(scope, i) == global)) return i;
    if (!set && !global) return -1;
    while (scope->globals.length < scope->names.length) push(&scope->globals, NULL);
    push(&scope->names, (void *)name), push(&scope->globals, global);
    return scope->names.length - 1;
}
static void name_shared(Hook *self, const char *name, const char *value) {
    if (shared_named(self->program, self->line->source, name)) fail(self->line, "`%s` is shared already", name);
    Global *global = take(sizeof *global);
    *global = (Global){.name = name, .home = self->line->source, .number = self->program->globals.length};
    push(&self->program->globals, global);
    push(&self->program->main, line_of(self->line, form("%s is %s", name, value)));
}

/* ---- phrases. Of lines that a phrase goes over, as `if Q`, its lines, `else`, and its lines, AT is the one read now */
typedef struct { Program *program; Scope *scope; List *lines; size_t at; Tokens tokens; } Reader;
static Node *part_read(Reader *r, int from, int to);
static List read_all_lines(Program *program, Scope *scope, List *lines);
static bool same(Token a, Token b) { return a.kind != STRING && b.kind != STRING && !strcmp(a.text, b.text); }

static Tokens line_tokens(const Line *line) { /* `T["K"]` is said `T part "K"` */
    Tokens said = tokens_of(line, line->text);
    int length = 0;
    for (int t = 0; t < said.length; t++) {
        Token token = said.at[t];
        if (token.kind == MARK && !strcmp(token.text, "]")) continue;
        if (token.kind == MARK && !strcmp(token.text, "[")) token.kind = WORD, token.text = "part";
        said.at[length++] = token;
    }
    said.length = length;
    return said;
}

static Node *named_node(Reader *r, const char *name, bool set, int from, int to) {
    Node *node = node_of(VARIABLE, 0, from, to);
    node->text = name, node->variable = name_number(r->program, r->lines->at[r->at], r->scope, name, set);
    return node;
}
/* whether tokens FROM..TO say PATTERN from its token P on; fills in the places of NODE */
static bool fits(Reader *r, Word *word, const Tokens *pattern, int p, int from, int to, Node *node) {
    int place;
    if (p == pattern->length) return from == to;
    if (!is_slot(pattern->at[p].text, &place)) return from < to && same(pattern->at[p], r->tokens.at[from]) && fits(r, word, pattern, p + 1, from + 1, to, node);
    if (block_places(word) & 1u << place) { /* the lines under this one, and what comes after them is the next line */
        if (from != to || r->at >= r->lines->length) return false;
        Line *line = r->lines->at[r->at];
        if (!line->below.length) return false;
        const Tokens tokens = r->tokens;
        const size_t at = r->at;
        if (p + 1 < pattern->length) {
            if (++r->at == r->lines->length) return r->at = at, false;
            r->tokens = line_tokens(r->lines->at[r->at]);
            if (!fits(r, word, pattern, p + 1, 0, r->tokens.length, node)) return r->tokens = tokens, r->at = at, false;
        }
        r->tokens = tokens;
        node->at[place] = node_of(BLOCK, 0, from, to);
        node->at[place]->block = read_all_lines(r->program, r->scope, &line->below);
        return true;
    }
    int next;
    const bool last = p + 1 == pattern->length || (is_slot(pattern->at[p + 1].text, &next) && block_places(word) & 1u << next); /* on this line */
    for (int end = last ? to : to - 1; end > from; end = last ? from : end - 1) {
        const Token *first = &r->tokens.at[from];
        if (word->sign[place]) { /* `ⁿ is N`: the sign is the name `n` */
            if (first->kind != SIGN || strcmp(first->text, word->sign[place])) return false;
            char *name = copy(word->names[place], strlen(word->names[place]));
            for (char *c = name; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 'a' - 'A';
            node->at[place] = named_node(r, name, false, from, end);
            return end == from + 1 && node->at[place]->variable >= 0 && fits(r, word, pattern, p + 1, end, to, node);
        }
        const bool named = node->naming == place + 1 || changed_places(word) & 1u << place, written = places_named(word, &word->its_name) & 1u << place;
        if ((named || written) && (end != from + 1 || first->kind != WORD)) continue;
        if (!last && !is_slot(pattern->at[p + 1].text, NULL) && !same(pattern->at[p + 1], r->tokens.at[end])) continue;
        if (!fits(r, word, pattern, p + 1, end, to, node)) continue;
        if (written) node->at[place] = node_of(STRING_VALUE, 0, from, end), node->at[place]->text = form("\"%s\"", first->text);
        else if (named) node->at[place] = named_node(r, first->text, true, from, end);
        else node->at[place] = part_read(r, from, end);
        if (node->at[place]) return true;
    }
    return false;
}
static Node *part_read(Reader *r, int from, int to) {
    const Token *only = &r->tokens.at[from];
    const Line *line = r->lines->at[r->at];
    if (to == from + 1) {
        const What what = only->kind == STRING ? STRING_VALUE : only->kind == NUMBER ? strchr(only->text, '.') ? REAL : INTEGER : VARIABLE;
        const int variable = what == VARIABLE ? name_number(r->program, line, r->scope, only->text, false) : 0;
        if (variable >= 0) {
            Node *node = node_of(what, 0, from, to);
            node->text = only->text, node->variable = variable;
            return node;
        }
    }
    for (size_t w = 0; w < 2 * r->program->words.length; w++) { /* first those that start with a word, then those with a place */
        Word *word = r->program->words.at[w % r->program->words.length];
        if (!sees(line, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Tokens *pattern = word->patterns.at[k];
            if (is_slot(pattern->at[0].text, NULL) != (w >= r->program->words.length)) continue;
            Node *node = node_of(CALL, word->takes, from, to);
            const size_t at = r->at;
            node->word = word, node->naming = fact_of(word, FACT_HAS_ITS_NAME);
            if (!fits(r, word, pattern, 0, from, to, node)) { r->at = at; continue; }
            for (int n = 0; n < word->takes; n++) /* a place of the word that this one is written in: its own */
                if (word->around & 1u << n) node->at[n] = named_node(r, word->names[n], false, from, to);
            return node;
        }
    }
    return NULL;
}
/* a line that is written as a `mistake` says, whose last place takes the rest of it */
static void mistakes_said(const Reader *r, const Line *line) {
    for (size_t m = 0; m < r->program->mistakes.length; m++) {
        const Mistake *mistake = r->program->mistakes.at[m];
        const int last = mistake->words.length - 1;
        int t = 0;
        while (t < last && t < r->tokens.length && same(mistake->words.at[t], r->tokens.at[t])) t++;
        const char *place = t == last && t < r->tokens.length ? strstr(mistake->write, mistake->words.at[last].text) : NULL;
        if (place) fail(line, "%s: `%.*s%s`", mistake->because, (int)(place - mistake->write), mistake->write, line->text + r->tokens.at[t].at);
    }
}
static void needs_resource(const Line *line, const Source *home) {
    for (size_t i = 0; i < line->source->uses.length; i++)
        if (!strcmp(((const Source *)line->source->uses.at[i])->path, home->path)) return;
    fail(line, "this line needs the resource `%s`", use_name(line->file, home->path));
}
/* a line that a word or a statement of a file not used here could read: which resource brings it */
static void resource_said(const Reader *r, const Line *line) {
    const Program *all = load_all();
    for (size_t i = 0; i < all->declared.length; i++) {
        const Declared *entry = all->declared.at[i];
        if (!strcmp(entry->kind, "statement") && entry->starts && !strncmp(line->text, entry->starts, strlen(entry->starts)))
            needs_resource(line, entry->home);
    }
    for (size_t w = 0; w < all->words.length; w++) {
        const Word *word = all->words.at[w];
        const Tokens *pattern = word->patterns.at[0];
        bool said = !word->own;
        for (int p = 0, t = 0; said && p < pattern->length; p++) {
            if (is_slot(pattern->at[p].text, NULL)) continue;
            while (t < r->tokens.length && !same(pattern->at[p], r->tokens.at[t])) t++;
            said = t++ < r->tokens.length;
        }
        if (said) needs_resource(line, word->line->source);
    }
}
static List read_all_lines(Program *program, Scope *scope, List *lines) {
    List read = {0};
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        Reader r = {program, scope, lines, i, line_tokens(line)};
        Statement *statement = take(sizeof *statement);
        *statement = (Statement){.line = line, .node = part_read(&r, 0, r.tokens.length)};
        if (!statement->node) mistakes_said(&r, line), resource_said(&r, line), fail(line, "no word fits this line");
        i = r.at;
        push(&read, statement);
    }
    return read;
}
static List lines_read(Hook *self) { return read_all_lines(self->program, self->scope, self->lines); }

/* ---- a body in C: `int, value kept -> int or text`. What is after a `:` is what the C works out in the word's place: `: <` */
static void native_read(Word *word, List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        const Tokens said = tokens_of(line, line->text);
        Version *version = version_added(word, line);
        int t = 0, place = 0;
        for (; t < said.length && strcmp(said.at[t].text, "->"); t++) {
            const char *text = said.at[t].text, *kind = kind_named(text);
            if (!strcmp(text, ",")) continue;
            while (block_places(word) & 1u << place) place++;
            if (!strcmp(text, "kept") && place) word->keeps |= 1u << (place - 1);
            else if (kind && place < word->takes) version->given[place++] = kind;
            else fail(line, "`%s` is no kind of a place", text);
        }
        for (t++; t < said.length; t++) {
            const char *text = said.at[t].text, *kind = kind_named(text);
            if (!strcmp(text, "or")) continue;
            if (!strcmp(text, ":") && t + 1 < said.length) { word->as_c = said.at[t + 1].text, word->answered = line; break; }
            for (int n = 0; !kind && n < word->takes; n++) if (!strcmp(text, word->names[n])) version->gives_places |= 1u << n;
            if (!kind) continue;
            version->gives = version->among.length ? "value" : kind;
            push(&version->among, (void *)kind);
        }
    }
}
