"""
KiCad LLM Assistant Plugin
Integrates ChatGPT/OpenAI to provide component summaries and context.
Compatible with KiCad 9.0
"""

import pcbnew
import wx
import os
import json
import urllib.request
import urllib.error
import ssl
from pathlib import Path


class LLMAssistantPlugin(pcbnew.ActionPlugin):
    """
    Action plugin that sends selected component information to ChatGPT
    and displays a summary.
    """

    def defaults(self):
        self.name = "LLM Component Assistant"
        self.category = "Analysis"
        self.description = "Get AI-powered summaries and context for selected components using ChatGPT"
        self.show_toolbar_button = True
        self.icon_file_name = os.path.join(os.path.dirname(__file__), "icon.png")
        self.dark_icon_file_name = os.path.join(os.path.dirname(__file__), "icon_dark.png")

    def Run(self):
        """Main entry point when plugin is executed."""
        # Get API key from config
        api_key = self.get_api_key()
        if not api_key:
            self.show_api_key_dialog()
            return

        # Get selected components
        selected_components = self.get_selected_components()

        if not selected_components:
            wx.MessageBox(
                "No components selected.\n\nPlease select one or more footprints in the PCB editor and try again.",
                "LLM Assistant",
                wx.OK | wx.ICON_INFORMATION
            )
            return

        # Build component info string
        component_info = self.build_component_info(selected_components)

        # Show progress dialog
        progress = wx.ProgressDialog(
            "LLM Assistant",
            "Querying ChatGPT for component information...",
            maximum=100,
            style=wx.PD_APP_MODAL | wx.PD_AUTO_HIDE
        )
        progress.Pulse()

        try:
            # Query LLM
            response = self.query_llm(api_key, component_info)
            progress.Update(100)
            progress.Destroy()

            # Display result
            self.show_result_dialog(selected_components, response)

        except Exception as e:
            progress.Destroy()
            wx.MessageBox(
                f"Error querying LLM:\n\n{str(e)}",
                "LLM Assistant - Error",
                wx.OK | wx.ICON_ERROR
            )

    def get_config_path(self):
        """Get the path to the config file."""
        # Store config in user's KiCad config directory
        if os.name == 'nt':  # Windows
            config_dir = os.path.join(os.environ.get('APPDATA', ''), 'kicad', '9.0')
        else:  # Linux/Mac
            config_dir = os.path.expanduser('~/.config/kicad/9.0')

        os.makedirs(config_dir, exist_ok=True)
        return os.path.join(config_dir, 'llm_assistant_config.json')

    def get_api_key(self):
        """Load API key from config file or environment."""
        # First check environment variable
        api_key = os.environ.get('OPENAI_API_KEY')
        if api_key:
            return api_key

        # Then check config file
        config_path = self.get_config_path()
        if os.path.exists(config_path):
            try:
                with open(config_path, 'r') as f:
                    config = json.load(f)
                    return config.get('api_key', '')
            except:
                pass
        return ''

    def save_api_key(self, api_key):
        """Save API key to config file."""
        config_path = self.get_config_path()
        config = {'api_key': api_key}
        try:
            with open(config_path, 'w') as f:
                json.dump(config, f)
            return True
        except Exception as e:
            wx.MessageBox(f"Failed to save API key: {e}", "Error", wx.OK | wx.ICON_ERROR)
            return False

    def show_api_key_dialog(self):
        """Show dialog to enter API key."""
        dialog = wx.TextEntryDialog(
            None,
            "Enter your OpenAI API key:\n\n"
            "Get your API key from: https://platform.openai.com/api-keys\n\n"
            "You can also set the OPENAI_API_KEY environment variable.",
            "LLM Assistant - API Key Required",
            "",
            style=wx.OK | wx.CANCEL | wx.TE_PASSWORD
        )

        if dialog.ShowModal() == wx.ID_OK:
            api_key = dialog.GetValue().strip()
            if api_key:
                if self.save_api_key(api_key):
                    wx.MessageBox(
                        "API key saved successfully!\n\nPlease run the plugin again.",
                        "LLM Assistant",
                        wx.OK | wx.ICON_INFORMATION
                    )
        dialog.Destroy()

    def get_selected_components(self):
        """Get list of selected footprints/components."""
        components = []

        try:
            # Get current selection
            selection = pcbnew.GetCurrentSelection()

            for item in selection:
                if type(item).__name__ == 'FOOTPRINT':
                    comp_info = {
                        'reference': item.GetReference(),
                        'value': item.GetValue(),
                        'footprint': item.GetFPIDAsString(),
                        'description': item.GetDescription() if hasattr(item, 'GetDescription') else '',
                        'keywords': item.GetKeywords() if hasattr(item, 'GetKeywords') else '',
                        'layer': item.GetLayerName(),
                        'properties': {}
                    }

                    # Try to get custom properties/fields
                    try:
                        if hasattr(item, 'GetPropertiesNative'):
                            props = item.GetPropertiesNative()
                            for key in props:
                                comp_info['properties'][key] = props[key]
                        elif hasattr(item, 'GetProperties'):
                            props = item.GetProperties()
                            for key in props:
                                comp_info['properties'][key] = props[key]
                    except:
                        pass

                    # Get pad count
                    try:
                        comp_info['pad_count'] = item.GetPadCount()
                    except:
                        pass

                    components.append(comp_info)

        except Exception as e:
            # Fallback: try to get from board
            try:
                board = pcbnew.GetBoard()
                if board:
                    for fp in board.GetFootprints():
                        if fp.IsSelected():
                            comp_info = {
                                'reference': fp.GetReference(),
                                'value': fp.GetValue(),
                                'footprint': fp.GetFPIDAsString(),
                                'description': fp.GetDescription() if hasattr(fp, 'GetDescription') else '',
                            }
                            components.append(comp_info)
            except:
                pass

        return components

    def build_component_info(self, components):
        """Build a formatted string with component information."""
        info_parts = []

        for comp in components:
            part = f"Component: {comp.get('reference', 'Unknown')}\n"
            part += f"  Value: {comp.get('value', 'N/A')}\n"
            part += f"  Footprint: {comp.get('footprint', 'N/A')}\n"

            if comp.get('description'):
                part += f"  Description: {comp['description']}\n"
            if comp.get('keywords'):
                part += f"  Keywords: {comp['keywords']}\n"
            if comp.get('pad_count'):
                part += f"  Pad Count: {comp['pad_count']}\n"
            if comp.get('properties'):
                for key, val in comp['properties'].items():
                    part += f"  {key}: {val}\n"

            info_parts.append(part)

        return "\n".join(info_parts)

    def query_llm(self, api_key, component_info):
        """Query OpenAI ChatGPT API for component summary."""

        prompt = f"""You are an expert electronics engineer assistant. Analyze the following electronic component(s) from a KiCad PCB design and provide:

1. A brief description of what each component is and its typical function
2. Common applications and use cases
3. Important specifications to consider
4. Any relevant design tips or considerations
5. Links to datasheets or additional resources if you know them

Component Information:
{component_info}

Please provide a clear, concise, and helpful summary."""

        # Prepare the API request
        url = "https://api.openai.com/v1/chat/completions"

        headers = {
            "Content-Type": "application/json",
            "Authorization": f"Bearer {api_key}"
        }

        data = {
            "model": "gpt-4o-mini",  # Cost-effective model, can be changed to gpt-4o for better results
            "messages": [
                {
                    "role": "system",
                    "content": "You are an expert electronics engineer assistant helping with PCB design in KiCad. Provide accurate, technical, and helpful information about electronic components."
                },
                {
                    "role": "user",
                    "content": prompt
                }
            ],
            "max_tokens": 1500,
            "temperature": 0.7
        }

        # Make the request
        req = urllib.request.Request(
            url,
            data=json.dumps(data).encode('utf-8'),
            headers=headers,
            method='POST'
        )

        # Handle SSL
        ssl_context = ssl.create_default_context()

        try:
            with urllib.request.urlopen(req, context=ssl_context, timeout=60) as response:
                result = json.loads(response.read().decode('utf-8'))
                return result['choices'][0]['message']['content']
        except urllib.error.HTTPError as e:
            error_body = e.read().decode('utf-8')
            try:
                error_json = json.loads(error_body)
                error_msg = error_json.get('error', {}).get('message', str(e))
            except:
                error_msg = error_body
            raise Exception(f"API Error ({e.code}): {error_msg}")
        except urllib.error.URLError as e:
            raise Exception(f"Network Error: {str(e.reason)}")

    def show_result_dialog(self, components, response):
        """Show the LLM response in a dialog."""
        # Create a custom dialog for better display
        dialog = wx.Dialog(
            None,
            title="LLM Component Analysis",
            size=(700, 500),
            style=wx.DEFAULT_DIALOG_STYLE | wx.RESIZE_BORDER
        )

        # Create sizer
        sizer = wx.BoxSizer(wx.VERTICAL)

        # Header
        refs = [c.get('reference', '?') for c in components]
        header = wx.StaticText(dialog, label=f"Analysis for: {', '.join(refs)}")
        header.SetFont(header.GetFont().Bold())
        sizer.Add(header, 0, wx.ALL, 10)

        # Response text
        text_ctrl = wx.TextCtrl(
            dialog,
            value=response,
            style=wx.TE_MULTILINE | wx.TE_READONLY | wx.TE_RICH2 | wx.TE_AUTO_URL
        )
        text_ctrl.SetFont(wx.Font(10, wx.FONTFAMILY_MODERN, wx.FONTSTYLE_NORMAL, wx.FONTWEIGHT_NORMAL))
        sizer.Add(text_ctrl, 1, wx.EXPAND | wx.LEFT | wx.RIGHT, 10)

        # Buttons
        btn_sizer = wx.BoxSizer(wx.HORIZONTAL)

        copy_btn = wx.Button(dialog, label="Copy to Clipboard")
        copy_btn.Bind(wx.EVT_BUTTON, lambda e: self.copy_to_clipboard(response))
        btn_sizer.Add(copy_btn, 0, wx.ALL, 5)

        close_btn = wx.Button(dialog, wx.ID_CLOSE, "Close")
        close_btn.Bind(wx.EVT_BUTTON, lambda e: dialog.Close())
        btn_sizer.Add(close_btn, 0, wx.ALL, 5)

        sizer.Add(btn_sizer, 0, wx.ALIGN_RIGHT | wx.ALL, 5)

        dialog.SetSizer(sizer)
        dialog.ShowModal()
        dialog.Destroy()

    def copy_to_clipboard(self, text):
        """Copy text to clipboard."""
        if wx.TheClipboard.Open():
            wx.TheClipboard.SetData(wx.TextDataObject(text))
            wx.TheClipboard.Close()
            wx.MessageBox("Copied to clipboard!", "LLM Assistant", wx.OK | wx.ICON_INFORMATION)


# Register the plugin
LLMAssistantPlugin().register()
