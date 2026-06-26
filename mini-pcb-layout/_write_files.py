import os

base = r"F:\nano-everything\mini-electronic-info\18. mini-emc-signal-integrity\mini-pcb-layout"
total_lines = [0]

def w(relpath, content):
    path = os.path.join(base, relpath)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(content)
    lc = content.count("\n") + 1
    total_lines[0] += lc
    print(f"  {relpath}: {lc} lines")

print("=== Writing header files ===")
