import sys

p = 'ui.c'
s = open(p, encoding='utf-8', errors='replace').read()

# struct: add label_zh
s = s.replace('''  const void *reference;
  uint8_t flags;
} __attribute__((packed)) menuitem_t;''', '''  const void *reference;
  uint8_t flags;
  const char *label_zh;
} __attribute__((packed)) menuitem_t;''')

BS = ord('\\')

def split_top(expr):
    parts = []
    depth = 0
    inq = False
    esc = False
    start = 0
    for i, c in enumerate(expr):
        if inq:
            if esc:
                esc = False
            elif ord(c) == BS:
                esc = True
            elif c == '"':
                inq = False
        else:
            if c == '"':
                inq = True
            elif c in '([':
                depth += 1
            elif c in ')]':
                depth -= 1
            elif c == ',' and depth == 0:
                parts.append(expr[start:i])
                start = i + 1
    parts.append(expr[start:])
    return parts


def untT(expr, half):
    out = ''
    i = 0
    n = len(expr)
    found = False
    while i < n:
        if expr.startswith('T(', i) and (i == 0 or not (expr[i - 1].isalnum() or expr[i - 1] == '_')):
            j = i + 2
            depth = 1
            inq = False
            esc = False
            args_start = j
            while j < n:
                c = expr[j]
                if inq:
                    if esc:
                        esc = False
                    elif ord(c) == BS:
                        esc = True
                    elif c == '"':
                        inq = False
                else:
                    if c == '"':
                        inq = True
                    elif c == '(':
                        depth += 1
                    elif c == ')':
                        depth -= 1
                        if depth == 0:
                            break
                j += 1
            args = split_top(expr[args_start:j])
            if len(args) >= 2:
                out += args[half].strip()
                found = True
                i = j + 1
                continue
        out += expr[i]
        i += 1
    return out, found


out = []
for line in s.splitlines(True):
    if 'MT_' not in line or 'T(' not in line:
        out.append(line)
        continue
    bstart = line.find('{')
    if bstart < 0:
        out.append(line)
        continue
    depth = 0
    inq = False
    esc = False
    bend = -1
    for i in range(bstart, len(line)):
        c = line[i]
        if inq:
            if esc:
                esc = False
            elif ord(c) == BS:
                esc = True
            elif c == '"':
                inq = False
        else:
            if c == '"':
                inq = True
            elif c == '{':
                depth += 1
            elif c == '}':
                depth -= 1
                if depth == 0:
                    bend = i
                    break
    if bend < 0:
        out.append(line)
        continue
    fields = split_top(line[bstart + 1:bend])
    if len(fields) < 4:
        out.append(line)
        continue
    typ = fields[0].strip()
    data = fields[1].strip()
    label = fields[2].strip()
    ref = fields[3].strip()
    flags = fields[4].strip() if len(fields) > 4 else '0'
    en, found = untT(label, 0)
    zh, _ = untT(label, 1)
    if not found:
        out.append(line)
        continue
    newline = '  { %s, %s, %s, %s, %s, %s },\n' % (typ, data, en, ref, flags, zh)
    out.append(newline)

s = ''.join(out)
open(p, 'w', encoding='utf-8', errors='replace').write(s)
print('converted')
