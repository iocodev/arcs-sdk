import os
import fnmatch
import argparse
import sys
try:
    import yaml
except ImportError:
    yaml = None

_YAML_FILENAMES = ('sample.yaml', 'testcase.yaml')

def find_files(directory, filename):
    """递归查找指定目录下的文件"""
    matches = []
    for root, dirnames, filenames in os.walk(directory):
        for name in fnmatch.filter(filenames, filename):
            matches.append(os.path.join(root, name))
    return matches

def _has_yaml_in_ancestor(dir_path, search_root):
    """Check if any ancestor directory (up to search_root) already has a
    sample.yaml or testcase.yaml.  This identifies sub-projects managed by a
    parent via ExternalProject_Add that should not be checked independently."""
    search_root = os.path.normpath(os.path.abspath(search_root))
    current = os.path.normpath(os.path.abspath(dir_path))
    # Walk upward, stopping at (but not checking) search_root
    current = os.path.dirname(current)
    while current.startswith(search_root) and current != search_root:
        if any(os.path.exists(os.path.join(current, f)) for f in _YAML_FILENAMES):
            return True
        current = os.path.dirname(current)
    return False

def check_cmakelists_and_yaml(directory, verbose=False):
    """检查CMakeLists.txt文件和testcase.yaml/sample.yaml文件"""
    cmake_files = find_files(directory, 'CMakeLists.txt')
    if verbose:
        print(f"Found {len(cmake_files)} CMakeLists.txt files in {directory}")

    result = True
    sdk_files_count = 0
    yaml_missing_count = 0

    for cmake_file in cmake_files:
        with open(cmake_file, 'r', encoding='utf-8') as f:
            content = f.read()
            # Check for either arcs-sdk or listenai-cmake packages
            if ('find_package(arcs-sdk REQUIRED HINTS $ENV{ARCS_SDK_BASE})' in content or
                'find_package(listenai-cmake REQUIRED HINTS $ENV{ARCS_BASE})' in content):
                sdk_files_count += 1
                dir_path = os.path.dirname(cmake_file)

                # Skip sub-projects whose parent already owns a yaml
                # (e.g. firmware built via ExternalProject_Add)
                if _has_yaml_in_ancestor(dir_path, directory):
                    if verbose:
                        print(f"Skipping sub-project (parent has yaml): {dir_path}")
                    continue

                # 检查目录是否包含 'test' 子字符串 - 检查全路径
                is_test_dir = 'test' in dir_path.lower()
                yaml_filename = 'testcase.yaml' if is_test_dir else 'sample.yaml'
                yaml_file = os.path.join(dir_path, yaml_filename)

                if verbose:
                    print(f"Checking {cmake_file} -> {'test' if is_test_dir else 'normal'} directory")

                if not os.path.exists(yaml_file):
                    yaml_missing_count += 1
                    if is_test_dir:
                        print(f"{yaml_filename} not found in test directory: {dir_path}")
                    else:
                        print(f"{yaml_filename} not found in directory: {dir_path}")
                    result = False

    if verbose:
        print(f"Directory {directory}: Found {sdk_files_count} SDK CMakeLists.txt files, {yaml_missing_count} missing yaml files")

    return result

def extract_test_ids(yaml_file, verbose=False):
    """提取yaml中tests下的用例ID（key）列表；优先使用PyYAML，不可用时做轻量文本解析"""
    if yaml is not None:
        with open(yaml_file, 'r', encoding='utf-8') as f:
            data = yaml.safe_load(f)

        if not isinstance(data, dict) or 'tests' not in data:
            if verbose:
                print(f"Skipping yaml without `tests` mapping: {yaml_file}")
            return []

        tests = data['tests']
        if not isinstance(tests, dict):
            raise ValueError("`tests` must be a mapping")
        return list(tests.keys())

    # Fallback: 仅解析形如
    # tests:
    #   some.id:
    #     ...
    with open(yaml_file, 'r', encoding='utf-8') as f:
        lines = f.readlines()

    tests_line_index = None
    tests_indent = 0
    for i, line in enumerate(lines):
        stripped = line.strip()
        if not stripped or stripped.startswith('#'):
            continue
        leading = len(line) - len(line.lstrip(' '))
        if stripped == 'tests:' or stripped.startswith('tests: '):
            tests_line_index = i
            tests_indent = leading
            break

    if tests_line_index is None:
        if verbose:
            print(f"Skipping yaml without `tests` mapping: {yaml_file}")
        return []

    test_ids = []
    child_indent = None
    for line in lines[tests_line_index + 1:]:
        stripped = line.strip()
        if not stripped or stripped.startswith('#'):
            continue
        indent = len(line) - len(line.lstrip(' '))
        if indent <= tests_indent:
            break

        if stripped.startswith('-'):
            continue

        if not stripped.endswith(':'):
            continue

        key = stripped[:-1].strip()
        if not key:
            continue

        if child_indent is None:
            child_indent = indent
        if indent == child_indent:
            test_ids.append(key)

    return test_ids

def check_duplicate_test_ids(directories, verbose=False):
    """遍历所有sample.yaml/testcase.yaml，检查tests下的用例ID是否重复"""
    yaml_files = []
    for directory in directories:
        if not os.path.isdir(directory):
            continue
        for name in _YAML_FILENAMES:
            yaml_files.extend(find_files(directory, name))

    test_id_to_files = {}
    for yaml_file in yaml_files:
        try:
            test_ids = extract_test_ids(yaml_file, verbose=verbose)
        except Exception as e:
            print(f"Failed to parse yaml: {yaml_file} ({e})")
            return False

        for test_id in test_ids:
            test_id_to_files.setdefault(test_id, []).append(yaml_file)

    duplicates = {k: v for k, v in test_id_to_files.items() if len(v) > 1}
    if duplicates:
        print("Duplicate test IDs found across yaml files:")
        for test_id, files in sorted(duplicates.items()):
            print(f"  - {test_id}")
            for f in sorted(set(files)):
                print(f"      {f}")
        return False

    if verbose:
        print(f"No duplicate test IDs found across {len(yaml_files)} yaml files")
    return True

def main():
    parser = argparse.ArgumentParser(
        description='Check for CMakeLists.txt and testcase.yaml/sample.yaml files, and ensure test IDs are unique.'
    )
    parser.add_argument('-d', '--directory', type=str, nargs='+', required=True,
                        help='Directory to search for CMakeLists.txt files (can specify multiple directories).')
    parser.add_argument('-v', '--verbose', action='store_true',
                        help='Enable verbose output')
    args = parser.parse_args()
    
    if args.verbose:
        print(f"Starting check in directories: {', '.join(args.directory)}")
    
    all_valid = True
    for directory in args.directory:
        if os.path.isdir(directory):
            if args.verbose:
                print(f"\nChecking directory: {directory}")
            result = check_cmakelists_and_yaml(directory, verbose=args.verbose)
            all_valid = all_valid and result
        else:
            print(f"Warning: {directory} is not a valid directory, skipping")

    # 额外检查：所有sample.yaml/testcase.yaml里tests下的key不能重复
    all_valid = all_valid and check_duplicate_test_ids(args.directory, verbose=args.verbose)
    
    if args.verbose:
        print(f"\nSummary: Check {'PASSED' if all_valid else 'FAILED'}")
    
    if not all_valid:
        print(f"testcases check failed")
        sys.exit(1)
    else:
        # Always print a success message regardless of verbose mode
        print("All directories have the correct yaml files. Check PASSED.")

if __name__ == "__main__":
    main()
