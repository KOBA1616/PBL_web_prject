import re
import os

def read_header_file(filepath):
    """
    Reads a C++ header file and extracts the string content inside R"..." blocks.
    """
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    # Matches PROGMEM = R"TAG(content)TAG";
    # or just simple R"(content)"
    # We assume the variable name suggests what it is.

    # Regex to find R"identifier(...)identifier"
    # The identifier can be anything, often HTML, CSS, JS, etc.
    # We want to capture the content inside the parentheses.

    # Standard pattern: R"TAG( ... )TAG"
    pattern = re.compile(r'R"([a-zA-Z0-9_]*)[\(](.*?)[\)]\1"', re.DOTALL)

    matches = pattern.findall(content)
    if not matches:
        print(f"Warning: No raw string literals found in {filepath}")
        return ""

    # Concatenate all found blocks (usually there's just one or a few sequential ones)
    full_content = ""
    for match in matches:
        full_content += match[1]

    return full_content

def generate_local_site():
    base_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    include_dir = os.path.join(base_dir, 'include')

    print(f"Reading files from {include_dir}...")

    # Read components
    html_base = read_header_file(os.path.join(include_dir, 'html_base.h'))
    css_styles = read_header_file(os.path.join(include_dir, 'css_styles.h'))
    web_client = read_header_file(os.path.join(include_dir, 'web_client.h'))

    # html_base.h contains header, body start, and footer.
    # We need to split it or process it.
    # Actually, looking at html_base.h:
    # html_header -> ... <style>
    # html_body_start -> </style></head><body> ... <script>
    # html_footer -> </script></body></html>

    # The read_header_file function concatenates all raw strings.
    # So `html_base` string will contain:
    # content of html_header + content of html_body_start + content of html_footer
    # BUT they are separate variables in the file.
    # The regex finds all of them and concatenates them.
    # Let's see if the order is preserved. Yes, findall returns in order.
    # In html_base.h, they are defined in order: html_header, html_body_start, html_footer.

    # However, we need to inject CSS between header and body_start (inside <style>...</style>?)
    # Wait, html_header ends with <style>
    # html_body_start starts with </style>
    # So if we concatenate them directly, we get <style></style>.
    # We need to insert CSS in between.

    # Let's refine the extraction to map variable names to content.
    components = {}

    def extract_variable(filepath, var_name):
        with open(filepath, 'r', encoding='utf-8') as f:
            content = f.read()
        # Regex to find: const char var_name[] PROGMEM = R"TAG(...)TAG";
        pattern = re.compile(r'const\s+char\s+' + var_name + r'\[\]\s+PROGMEM\s*=\s*R"([a-zA-Z0-9_]*)[\(](.*?)[\)]\1"\s*;', re.DOTALL)
        match = pattern.search(content)
        if match:
            return match.group(2)
        return None

    html_header = extract_variable(os.path.join(include_dir, 'html_base.h'), 'html_header')
    html_body_start = extract_variable(os.path.join(include_dir, 'html_base.h'), 'html_body_start')
    html_footer = extract_variable(os.path.join(include_dir, 'html_base.h'), 'html_footer')

    css_content = extract_variable(os.path.join(include_dir, 'css_styles.h'), 'css_styles')
    js_content = extract_variable(os.path.join(include_dir, 'web_client.h'), 'web_client_js')

    if not all([html_header, html_body_start, html_footer, css_content, js_content]):
        print("Error: Could not extract all components.")
        if not html_header: print("Missing html_header")
        if not html_body_start: print("Missing html_body_start")
        if not html_footer: print("Missing html_footer")
        if not css_content: print("Missing css_content")
        if not js_content: print("Missing js_content")
        return

    # Construct the final HTML
    final_html = html_header + css_content + html_body_start + js_content + html_footer

    output_path = os.path.join(base_dir, 'index.html')
    with open(output_path, 'w', encoding='utf-8') as f:
        f.write(final_html)

    print(f"Successfully generated {output_path}")

if __name__ == "__main__":
    generate_local_site()
