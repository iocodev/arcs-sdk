import os
import shutil
import argparse

def read_deployignore(file_path):
    """读取 .deployignore 文件，并返回一个忽略模式列表"""
    ignore_patterns = []
    if os.path.exists(file_path):
        with open(file_path, 'r', encoding='utf-8') as f:
            for line in f:
                line = line.strip()
                if line and not line.startswith('#'):
                    ignore_patterns.append(line)
    return ignore_patterns

def should_ignore(relative_path, ignore_patterns):
    """检查文件或目录的相对路径是否应该被忽略"""
    # 规范化路径，确保使用正斜杠
    relative_path = relative_path.replace('\\', '/')
    # 移除前导 ./ (不能用 lstrip，因为它会移除所有 . 和 / 字符)
    if relative_path.startswith('./'):
        relative_path = relative_path[2:]

    for pattern in ignore_patterns:
        # 规范化模式
        pattern = pattern.replace('\\', '/')
        # 移除前导 ./
        if pattern.startswith('./'):
            pattern = pattern[2:]

        if pattern.endswith('/'):
            # 目录模式，去掉末尾的斜杠
            pattern = pattern[:-1]

        # 1. 完全匹配相对路径
        if relative_path == pattern:
            print(f"ignore (exact match): {relative_path}")
            return True

        # 2. 如果是目录，检查是否在该目录下
        if relative_path.startswith(pattern + '/'):
            print(f"ignore (under directory): {relative_path} (pattern: {pattern})")
            return True

        # 3. 支持只匹配basename的情况(向后兼容)
        if '/' not in pattern:
            basename = os.path.basename(relative_path)
            if basename == pattern:
                print(f"ignore (basename match): {relative_path} (basename: {basename})")
                return True

    return False

def copy_with_ignore(src, dst, ignore_patterns):
    """将文件从 src 复制到 dst，忽略 .deployignore 中的配置"""
    os.makedirs(dst, exist_ok=True)
    for root, dirs, files in os.walk(src):

        # 计算当前目录的相对路径
        relative_path = os.path.relpath(root, src)

        # 过滤被忽略的目录 - 传递相对路径
        dirs[:] = [d for d in dirs if not should_ignore(
            os.path.join(relative_path, d) if relative_path != '.' else d,
            ignore_patterns
        )]

        # 如果当前目录被忽略，跳过该目录及其内容
        if relative_path != '.' and should_ignore(relative_path, ignore_patterns):
            continue

        # 创建目标目录
        target_dir = os.path.join(dst, relative_path)
        os.makedirs(target_dir, exist_ok=True)

        for file_name in files:
            # 计算文件的相对路径
            file_relative_path = os.path.join(relative_path, file_name) if relative_path != '.' else file_name
            if not should_ignore(file_relative_path, ignore_patterns):
                file_path = os.path.join(root, file_name)
                shutil.copy(file_path, target_dir)


if __name__ == "__main__":
    # 设置命令行参数解析
    parser = argparse.ArgumentParser(description='Copy files while ignoring patterns from .deployignore.')
    parser.add_argument('-s', '--source', type=str, required=True, help='The source directory to copy files from.')
    parser.add_argument('-d', '--destination', type=str, required=True, help='The destination directory to copy files to.')
    parser.add_argument('-i','--deployignore', type=str, default='.deployignore', help='Path to the .deployignore file.')

    args = parser.parse_args()

    # 读取 .deployignore 文件
    deployignore_file = os.path.join(args.source, args.deployignore)
    ignore_patterns = read_deployignore(deployignore_file)

    # 执行文件复制
    copy_with_ignore(args.source, args.destination, ignore_patterns)
