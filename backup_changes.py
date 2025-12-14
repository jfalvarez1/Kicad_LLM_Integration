import os
import shutil

SOURCE_ROOT = 'kicad-source'
DEST_ROOT = 'src_overlay'

# List obtained from git status
files_to_copy = [
    'common/CMakeLists.txt',
    'common/properties/pg_cell_renderer.cpp',
    'eeschema/CMakeLists.txt',
    'eeschema/menubar.cpp',
    'eeschema/sch_edit_frame.cpp',
    'eeschema/tools/sch_actions.cpp',
    'eeschema/tools/sch_actions.h',
    'eeschema/tools/sch_editor_control.cpp',
    'eeschema/tools/sch_editor_control.h',
    'eeschema/widgets/panel_sch_selection_filter.cpp',
    'include/properties/pg_cell_renderer.h',
    'pcb_calculator/attenuators/bridget_tee_formula.h',
    'pcb_calculator/attenuators/pi_formula.h',
    'pcb_calculator/attenuators/splitter_formula.h',
    'pcb_calculator/attenuators/tee_formula.h',
    'pcb_calculator/eseries_display_help.h',
    'pcb_calculator/fusing_current_help.h',
    'pcb_calculator/galvanic_corrosion_help.h',
    'pcb_calculator/iec60664_help.h',
    'pcb_calculator/r_calculator_help.h',
    'pcb_calculator/tracks_width_versus_current_formula.h',
    'pcbnew/dialogs/panel_setup_rules_help_10documentation.h',
    'pcbnew/dialogs/panel_setup_rules_help_1clauses.h',
    'pcbnew/dialogs/panel_setup_rules_help_2constraints.h',
    'pcbnew/dialogs/panel_setup_rules_help_3items.h',
    'pcbnew/dialogs/panel_setup_rules_help_4severity_names.h',
    'pcbnew/dialogs/panel_setup_rules_help_5examples.h',
    'pcbnew/dialogs/panel_setup_rules_help_6notes.h',
    'pcbnew/dialogs/panel_setup_rules_help_7properties.h',
    'pcbnew/dialogs/panel_setup_rules_help_8expression_functions.h',
    'pcbnew/dialogs/panel_setup_rules_help_9more_examples.h',
    'common/widgets/synthwave_checkbox.cpp',
    'eeschema/ai/ai_context.cpp',
    'eeschema/ai/ai_context.h',
    'eeschema/ai/ai_provider.h',
    'eeschema/ai/ai_provider_claude.cpp',
    'eeschema/ai/ai_provider_claude.h',
    'eeschema/ai/ai_provider_gemini.cpp',
    'eeschema/ai/ai_provider_gemini.h',
    'eeschema/ai/ai_provider_manager.cpp',
    'eeschema/ai/ai_provider_ollama.cpp',
    'eeschema/ai/ai_provider_ollama.h',
    'eeschema/ai/ai_provider_openai.cpp',
    'eeschema/ai/ai_provider_openai.h',
    'eeschema/dialogs/ai_ui_components.h',
    'eeschema/dialogs/dialog_ask_gemini.cpp',
    'eeschema/dialogs/dialog_ask_gemini.h',
    'eeschema/dialogs/dialog_ask_gemini_part1.cpp',
    'eeschema/dialogs/dialog_bom_optimizer.cpp',
    'eeschema/dialogs/dialog_bom_optimizer.h',
    'eeschema/dialogs/dialog_design_review.cpp',
    'eeschema/dialogs/dialog_design_review.h',
    'eeschema/dialogs/dialog_doc_generator.cpp',
    'eeschema/dialogs/dialog_doc_generator.h',
    'eeschema/dialogs/dialog_power_analysis.cpp',
    'eeschema/dialogs/dialog_power_analysis.h',
    'eeschema/dialogs/panel_ai_context.cpp',
    'eeschema/dialogs/panel_ai_context.h',
    'eeschema/dialogs/panel_ai_provider.cpp',
    'eeschema/dialogs/panel_ai_provider.h',
    'include/widgets/synthwave_checkbox.h'
]

print(f"Starting backup of {len(files_to_copy)} files...")

for file_rel_path in files_to_copy:
    src_path = os.path.join(SOURCE_ROOT, file_rel_path)
    dest_path = os.path.join(DEST_ROOT, file_rel_path)
    
    if os.path.exists(src_path):
        # Create dest directory if needed
        os.makedirs(os.path.dirname(dest_path), exist_ok=True)
        # Copy
        shutil.copy2(src_path, dest_path)
        print(f"Copied: {file_rel_path}")
    else:
        print(f"WARNING: Source file not found: {src_path}")

print("Backup complete.")
