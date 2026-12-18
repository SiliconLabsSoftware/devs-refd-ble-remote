#!/usr/bin/env python3
## @file mermaid_filter.py
#  @brief Convert fenced Mermaid blocks in Markdown to Doxygen HTML blocks.
#
#  Doxygen invokes this script with the Markdown source path as argv[1] and
#  consumes the transformed Markdown from stdout. All non-Mermaid content is
#  passed through unchanged.
import sys


def main(path: str) -> int:
    with open(path, "r", encoding="utf-8") as source_file:
        lines = source_file.readlines()

    output = []
    in_mermaid = False
    for line in lines:
        stripped = line.lstrip()
        if not in_mermaid:
            if stripped.startswith("```mermaid"):
                output.append("\\htmlonly\n")
                output.append('<div class="mermaid">\n')
                in_mermaid = True
                continue
            output.append(line)
            continue

        if stripped.startswith("```"):
            output.append("</div>\n")
            output.append("\\endhtmlonly\n")
            in_mermaid = False
            continue

        escaped = line.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        output.append(escaped)

    sys.stdout.write("".join(output))
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.stderr.write("usage: mermaid_filter.py <markdown-file>\n")
        sys.exit(2)
    sys.exit(main(sys.argv[1]))
