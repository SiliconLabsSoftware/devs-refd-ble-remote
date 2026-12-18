#!/usr/bin/env python3
"""Small cross-platform helpers for patching `.slcp` and `.slps` files."""
import argparse
import re
import sys
from pathlib import Path

# .slps
SLPS_SDK = r'(<properties key="projectCommon\.sdkId" value="com\.silabs\.sdk\.stack\.simplicity_sdk:)[^"]+'
SLPS_PARTID = r'(<properties key="projectCommon\.partId" value=")[^"]+'
# .slcp
SLCP_SDK = r"(^sdk:(?:\r\n|\r|\n)  vendor: silabs(?:\r\n|\r|\n)  id: simplicity_sdk(?:\r\n|\r|\n)  version: )[^\r\n]+"
SLCP_AIML = r"((?:^|\r\n|\r|\n)sdk_extension:(?:\r\n|\r|\n)- vendor: silabs(?:\r\n|\r|\n)  id: aiml(?:\r\n|\r|\n)  version: )[^\r\n]+"
MCU_ID_BODY = r"(?:EFR32|BGM|MGM|SIWG)[A-Z0-9]+"
MCU_ID = re.compile(rf"^{MCU_ID_BODY}$", re.I)
SLCP_DEVICE = rf"((?:^|\r\n|\r|\n)  id: ){MCU_ID_BODY}"
EFR32_PARTID_BODY = r"efr32([a-z]{2}\d{2})"
EFR32_PARTID = re.compile(EFR32_PARTID_BODY, re.I)

def _mcu_arg(value):
  mcu = value.strip()
  if not MCU_ID.match(mcu):
    raise argparse.ArgumentTypeError(f"unsupported MCU '{mcu}'")
  return mcu

def _partid(mcu):
  mcu_lc = mcu.lower()
  match = EFR32_PARTID.match(mcu_lc)
  if not match:
    sys.exit(f"error: cannot derive partId for MCU '{mcu}'")
  return f"mcu.arm.efr32.{match.group(1)}.{mcu_lc}"

def _patch_file(path, edits):
  path = Path(path)
  text = path.read_bytes().decode("utf-8")
  for pattern, repl in edits:
    text = re.sub(pattern, repl, text, count=1, flags=re.MULTILINE)
  path.write_bytes(text.encode("utf-8"))

def patch_slps(args):
  edits = [(SLPS_SDK, rf"\g<1>{args.sdk_version}")]
  if args.mcu:
    edits.append((SLPS_PARTID, rf"\g<1>{_partid(args.mcu)}"))
  _patch_file(args.slps, edits)

def patch_slcp(args):
  edits = [(SLCP_SDK, rf"\g<1>{args.sdk_version}")]
  if args.aiml_version:
    edits.append((SLCP_AIML, rf"\g<1>{args.aiml_version}"))
  if args.mcu:
    edits.append((SLCP_DEVICE, rf"\g<1>{args.mcu}"))
  _patch_file(args.slcp, edits)

def _add_patch_parser(sub, name, path_flag, func):
  parser = sub.add_parser(name)
  parser.add_argument(f"--{path_flag}", required=True)
  parser.add_argument("--sdk-version", required=True)
  parser.add_argument("--aiml-version")
  parser.add_argument("--mcu", type=_mcu_arg)
  parser.set_defaults(func=func)
  return parser

def main():
  parser = argparse.ArgumentParser(description=__doc__)
  sub = parser.add_subparsers(required=True)
  _add_patch_parser(sub, "patch-slps", "slps", patch_slps)
  _add_patch_parser(sub, "patch-slcp", "slcp", patch_slcp)
  args = parser.parse_args()
  args.func(args)

if __name__ == "__main__":
  main()
