import os
import shutil

SOURCE_ROOT = 'src_overlay'
DEST_ROOT = 'kicad-source'

# Get all files in src_overlay
files_to_copy = []
for root, dirs, files in os.walk(SOURCE_ROOT):
    for file in files:
        # Get relative path from src_overlay
        abs_path = os.path.join(root, file)
        rel_path = os.path.relpath(abs_path, SOURCE_ROOT)
        files_to_copy.append(rel_path)

print(f"Restoring {len(files_to_copy)} files from {SOURCE_ROOT} to {DEST_ROOT}...")

success_count = 0
for file_rel_path in files_to_copy:
    src_path = os.path.join(SOURCE_ROOT, file_rel_path)
    dest_path = os.path.join(DEST_ROOT, file_rel_path)
    
    # Ensure destination directory exists
    os.makedirs(os.path.dirname(dest_path), exist_ok=True)
    
    try:
        shutil.copy2(src_path, dest_path)
        print(f"Restored: {file_rel_path}")
        success_count += 1
    except Exception as e:
        print(f"ERROR copying {file_rel_path}: {e}")

print(f"Restoration complete. {success_count}/{len(files_to_copy)} files restored.")
