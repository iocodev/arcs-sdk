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

    console.log('Version switcher initialized');
});
