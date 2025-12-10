// Version switcher toggle functionality
document.addEventListener('DOMContentLoaded', function() {
    var versionSelector = document.querySelector('.rst-versions');
    if (versionSelector) {
        var currentVersion = versionSelector.querySelector('.rst-current-version');
        if (currentVersion) {
            currentVersion.addEventListener('click', function(e) {
                e.preventDefault();
                e.stopPropagation();
                versionSelector.classList.toggle('shift-up');
            });
        }

        // Close when clicking outside
        document.addEventListener('click', function(e) {
            if (!versionSelector.contains(e.target)) {
                versionSelector.classList.remove('shift-up');
            }
        });
    }

    // Update displayed version when a version link is clicked
    document.addEventListener('click', function(e) {
        if (e.target.tagName === 'A' && e.target.closest('.rst-other-versions')) {
            const versionName = e.target.textContent;
            const versionLabel = document.querySelector('.current-version-label');
            if (versionLabel) {
                versionLabel.textContent = versionName;
            }
        }
    }); 

    // Detect current version from URL and update label on page load
    function updateVersionFromURL() {
        const versionLabel = document.querySelector('.current-version-label');
        if (!versionLabel) return;

        const pathParts = window.location.pathname.split('/');
        let version = 'latest'; // default version

        // Look for version pattern in URL path
        for (const part of pathParts) {
            if (part.startsWith('v') || part === 'latest') {
                version = part;
                break;
            }
        }

        versionLabel.textContent = version;

        // 更新版本列表中各项的显示方式（strong 或 a 标签）
        updateVersionList(version);
    }
    
    // 根据当前版本更新版本列表的显示
    function updateVersionList(currentVersion) {
        const versionItems = document.querySelectorAll('.rst-other-versions dd');
        versionItems.forEach(item => {
            const link = item.querySelector('a');

            if (!link) return; // 如果没有链接，跳过

            const versionName = link.textContent.trim();

            // 所有版本保持可点击状态，只为当前版本添加样式标记
            if (versionName === currentVersion) {
                link.classList.add('current-version');
            } else {
                link.classList.remove('current-version');
            }
        });
    }

    // Update version label on page load
    updateVersionFromURL();
    
    console.log('Version switcher initialized');
});