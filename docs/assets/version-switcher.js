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
                versionLabel.textContent = 'v: ' + versionName;
            }
        }
    }); 
    
    console.log('Version switcher initialized');
});
