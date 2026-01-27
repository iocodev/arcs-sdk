#!/usr/bin/env python3
"""
更新 OSS 中的版本列表 JSON 文件
"""
import json
import sys
import os
import subprocess
from datetime import datetime
import re
import time
import uuid

OSS_BUCKET = os.environ.get('OSS_BUCKET', 'iflyos-external')
VERSIONS_FILE = 'arcs-sdk-versions.json'
VERSIONS_PATH = f'arcs-sdk/{VERSIONS_FILE}'
DOCS_BASE_URL = os.environ.get('DOCS_BASE_URL', 'https://docs2.listenai.com/arcs-sdk')

def validate_version(version):
    """验证版本格式"""
    pattern = r'^(latest|v\d+\.\d+\.\d+)$'
    return bool(re.match(pattern, version))

def download_json():
    """从 OSS 下载现有 JSON 文件"""
    import tempfile
    import uuid
    
    # 使用唯一临时文件名，避免并发冲突
    temp_file = f'/tmp/versions_{uuid.uuid4().hex[:8]}.json'
    cmd = ['sudo', '/opt/ossutil64', 'cp', 
           f'oss://{OSS_BUCKET}/{VERSIONS_PATH}', temp_file]
    
    try:
        result = subprocess.run(cmd, capture_output=True, check=True)
        with open(temp_file, 'r', encoding='utf-8') as f:
            data = json.load(f)
        os.remove(temp_file)
        return data
    except (subprocess.CalledProcessError, FileNotFoundError, json.JSONDecodeError):
        # 文件不存在或格式错误，返回空结构
        if os.path.exists(temp_file):
            os.remove(temp_file)
        return {'versions': []}

def upload_json(data):
    """上传 JSON 文件到 OSS"""
    import tempfile
    import uuid
    
    # 使用唯一临时文件名，避免并发冲突
    temp_file = f'/tmp/versions_new_{uuid.uuid4().hex[:8]}.json'
    try:
        with open(temp_file, 'w', encoding='utf-8') as f:
            json.dump(data, f, indent=2, ensure_ascii=False)
        
        cmd = ['sudo', '/opt/ossutil64', 'cp', temp_file, 
               f'oss://{OSS_BUCKET}/{VERSIONS_PATH}', '--update']
        subprocess.run(cmd, check=True)
    finally:
        if os.path.exists(temp_file):
            os.remove(temp_file)

def version_sort_key(version):
    """版本排序键"""
    name = version['name']
    if name == 'latest':
        return (0, 'latest')
    
    # 提取版本号
    version_str = name.lstrip('v')
    try:
        parts = tuple(map(int, version_str.split('.')))
        return (1, parts)  # 降序排列
    except:
        return (2, name)

def update_versions(new_version, max_retries=3):
    """更新版本列表（带重试机制，避免并发冲突）"""
    if not validate_version(new_version):
        print(f"Error: Invalid version format: {new_version}")
        print("Expected format: 'latest' or 'v{主版本号}.{次版本号}.{修订号}'")
        sys.exit(1)
    
    print(f"Updating versions JSON file...")
    print(f"New version: {new_version}")
    
    # 重试机制：如果检测到并发更新，重试
    for attempt in range(1, max_retries + 1):
        try:
            # 下载现有 JSON
            data = download_json()
            versions_before = data.get('versions', [])
            print(f"Attempt {attempt}/{max_retries}: Found {len(versions_before)} existing versions")
            
            # 检查版本是否已存在
            existing_index = None
            for i, v in enumerate(versions_before):
                if v['name'] == new_version:
                    existing_index = i
                    break
            
            # 构建版本对象
            version_obj = {
                'name': new_version,
                'url': f'{DOCS_BASE_URL}/{new_version}/zh/html/index.html',
                'label': new_version
            }
            
            if existing_index is not None:
                # 更新现有版本
                print(f"Version {new_version} already exists, updating...")
                versions_before[existing_index] = version_obj
                versions = versions_before
            else:
                # 添加新版本
                print(f"Adding new version: {new_version}")
                versions = versions_before + [version_obj]
            
            # 排序版本列表
            # latest 在前，其他按版本号降序
            latest_versions = [v for v in versions if v['name'] == 'latest']
            other_versions = [v for v in versions if v['name'] != 'latest']
            # 其他版本按版本号降序排列（新版本在前）
            other_versions.sort(key=lambda v: version_sort_key(v), reverse=True)
            # 将 latest 移到最前面
            versions = latest_versions + other_versions
            
            # 构建新 JSON
            new_data = {
                'versions': versions,
                'last_updated': datetime.utcnow().strftime('%Y-%m-%dT%H:%M:%SZ')
            }
            
            # 上传到 OSS
            print("Uploading updated versions file to OSS...")
            upload_json(new_data)
            
            print("Versions file updated successfully")
            print(f"Total versions: {len(versions)}")
            for v in versions:
                print(f"  - {v['name']} -> {v['url']}")
            return
            
        except Exception as e:
            if attempt < max_retries:
                wait_time = attempt * 2  # 递增等待时间：2s, 4s
                print(f"Warning: Update attempt {attempt} failed: {e}")
                print(f"Retrying in {wait_time} seconds...")
                time.sleep(wait_time)
            else:
                print(f"Error: Failed to update versions after {max_retries} attempts: {e}")
                raise

if __name__ == '__main__':
    if len(sys.argv) < 2:
        print("Error: Version name is required")
        print("Usage: python update-versions-json.py <version>")
        sys.exit(1)
    
    new_version = sys.argv[1]
    update_versions(new_version)
