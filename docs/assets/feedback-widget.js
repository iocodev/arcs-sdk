/**
 * ARCS SDK 文档反馈组件
 * 用于收集用户反馈并提交到 SeaTable
 */

(function() {
    'use strict';

    // SeaTable 表单提交配置（可通过 window.SEATABLE_FEEDBACK_CONFIG 覆盖）
    const DEFAULT_CONFIG = {
        formSubmitUrl: 'https://inner-table.listenai.com/api/v2.1/form-submit/6bb54f8a-2740-4bf5-a63e-836c37ec9406/',
        tableId: '0000'
    };
    
    // 合并外部配置
    const SEATABLE_CONFIG = Object.assign({}, DEFAULT_CONFIG, window.SEATABLE_FEEDBACK_CONFIG || {});

    // 获取当前文档信息
    function getDocumentInfo() {
        // 获取文档版本
        const versionLabel = document.querySelector('.current-version-label');
        const version = versionLabel ? versionLabel.textContent.trim() : 'latest';

        // 获取文档路径/面包屑导航
        let pagePath = '';
        const breadcrumbs = document.querySelectorAll('.wy-breadcrumbs li');
        if (breadcrumbs.length > 0) {
            const pathParts = [];
            breadcrumbs.forEach((crumb, index) => {
                // 跳过最后的 "Edit on GitHub" 等链接
                if (index < breadcrumbs.length - 1) {
                    const text = crumb.textContent.trim();
                    if (text && text !== '»') {
                        pathParts.push(text);
                    }
                }
            });
            pagePath = pathParts.join(' / ');
        }

        // 如果没有面包屑，尝试从标题获取
        if (!pagePath) {
            const title = document.querySelector('h1');
            pagePath = title ? title.textContent.trim() : document.title;
        }

        // 获取完整 URL
        const pageUrl = window.location.href;

        return {
            version: version,
            pagePath: pagePath,
            pageUrl: pageUrl
        };
    }

    // 提交反馈到 SeaTable
    async function submitFeedback(feedbackData) {
        const docInfo = getDocumentInfo();

        // 准备个人信息字段（合并姓名和邮箱）
        let personalInfo = '';
        if (feedbackData.name && feedbackData.email) {
            personalInfo = `${feedbackData.name}（${feedbackData.email}）`;
        } else if (feedbackData.name) {
            personalInfo = feedbackData.name;
        } else if (feedbackData.email) {
            personalInfo = feedbackData.email;
        }

        // 准备提交的数据，按照 SeaTable 表单要求的格式
        const rowData = {
            '文档目录': docInfo.pagePath || '未知页面',
            '提交日期': new Date().toISOString().split('T')[0], // YYYY-MM-DD 格式
            '文档版本': docInfo.version || 'latest',
            '问题描述': feedbackData.feedback,
            '个人信息': personalInfo,
            '备注': `页面URL: ${docInfo.pageUrl}`
        };

        // 使用表单提交方式
        return submitViaForm(rowData);
    }

    // 通过 SeaTable 表单 API 提交
    async function submitViaForm(rowData) {
        try {
            // 构建 FormData
            const formData = new FormData();
            formData.append('table_id', SEATABLE_CONFIG.tableId);
            formData.append('row_data', JSON.stringify(rowData));

            console.log('提交反馈数据:', {
                table_id: SEATABLE_CONFIG.tableId,
                row_data: rowData
            });

            // 提交到 SeaTable 表单接口
            const response = await fetch(SEATABLE_CONFIG.formSubmitUrl, {
                method: 'POST',
                body: formData
            });

            // 检查响应状态
            if (!response.ok) {
                const errorText = await response.text();
                console.error('API 响应错误:', errorText);
                throw new Error(`提交失败: ${response.status} ${response.statusText}`);
            }

            // 解析响应
            let result;
            try {
                result = await response.json();
            } catch (e) {
                // 如果响应不是 JSON，可能是成功但没有返回数据
                result = { success: true };
            }

            console.log('提交成功:', result);
            return { success: true, data: result };

        } catch (error) {
            console.error('表单提交失败:', error);
            throw error;
        }
    }

    // 初始化反馈组件
    function initFeedbackWidget() {
        // 创建反馈按钮 HTML
        const feedbackHTML = `
            <button class="feedback-button" id="feedbackButton" title="提交反馈">
                提交反馈
            </button>

            <div class="feedback-modal-overlay" id="feedbackModal">
                <div class="feedback-modal">
                    <button class="feedback-modal-close" id="feedbackClose">×</button>
                    
                    <div class="feedback-message" id="feedbackMessage"></div>
                    
                    <form class="feedback-form" id="feedbackForm">
                        <div class="feedback-form-group">
                            <label for="feedbackContent"></label>
                            <textarea 
                                id="feedbackContent" 
                                name="feedback" 
                                required 
                                placeholder="请描述您遇到的问题或建议..."
                            ></textarea>
                        </div>
                        <div class="feedback-contact-info">
                            <p>如果希望我们联系您，请留下信息</p>
                            <div class="feedback-contact-fields">
                                <div class="feedback-form-group">
                                    <label for="feedbackName">姓名</label>
                                    <input 
                                        type="text" 
                                        id="feedbackName" 
                                        name="name"
                                        placeholder="您的姓名"
                                    />
                                </div>
                                <div class="feedback-form-group">
                                    <label for="feedbackEmail">邮箱</label>
                                    <input 
                                        type="email" 
                                        id="feedbackEmail" 
                                        name="email"
                                        placeholder="您的邮箱"
                                    />
                                </div>
                            </div>
                        </div>

                        <button type="submit" class="feedback-submit-btn">提交</button>
                    </form>
                </div>
            </div>
        `;

        // 将 HTML 插入到页面
        document.body.insertAdjacentHTML('beforeend', feedbackHTML);

        // 获取元素
        const feedbackButton = document.getElementById('feedbackButton');
        const feedbackModal = document.getElementById('feedbackModal');
        const feedbackClose = document.getElementById('feedbackClose');
        const feedbackForm = document.getElementById('feedbackForm');
        const feedbackMessage = document.getElementById('feedbackMessage');

        // 显示消息
        function showMessage(message, type) {
            feedbackMessage.textContent = message;
            feedbackMessage.className = `feedback-message ${type}`;
            setTimeout(() => {
                feedbackMessage.className = 'feedback-message';
            }, 5000);
        }

        // 打开弹窗
        feedbackButton.addEventListener('click', function() {
            feedbackModal.classList.add('active');
            document.body.style.overflow = 'hidden';
        });

        // 关闭弹窗
        function closeModal() {
            feedbackModal.classList.remove('active');
            document.body.style.overflow = '';
            feedbackForm.reset();
            feedbackMessage.className = 'feedback-message';
        }

        feedbackClose.addEventListener('click', closeModal);

        // 点击遮罩关闭
        feedbackModal.addEventListener('click', function(e) {
            if (e.target === feedbackModal) {
                closeModal();
            }
        });

        // ESC 键关闭
        document.addEventListener('keydown', function(e) {
            if (e.key === 'Escape' && feedbackModal.classList.contains('active')) {
                closeModal();
            }
        });

        // 表单提交
        feedbackForm.addEventListener('submit', async function(e) {
            e.preventDefault();

            const formData = new FormData(feedbackForm);
            const feedbackData = {
                feedback: formData.get('feedback'),
                name: formData.get('name'),
                email: formData.get('email')
            };

            // 验证反馈内容
            if (!feedbackData.feedback || feedbackData.feedback.trim() === '') {
                showMessage('请输入反馈内容', 'error');
                return;
            }

            // 禁用提交按钮
            const submitBtn = feedbackForm.querySelector('.feedback-submit-btn');
            submitBtn.disabled = true;
            submitBtn.textContent = '提交中...';

            try {
                const result = await submitFeedback(feedbackData);
                
                if (result.success) {
                    showMessage('感谢您的反馈！我们已收到您的意见。', 'success');
                    feedbackForm.reset();
                    
                    // 3秒后关闭弹窗
                    setTimeout(() => {
                        closeModal();
                    }, 3000);
                } else {
                    showMessage('提交失败，请稍后重试。', 'error');
                }
            } catch (error) {
                console.error('提交反馈失败:', error);
                showMessage('提交失败，请稍后重试。', 'error');
            } finally {
                submitBtn.disabled = false;
                submitBtn.textContent = '提交';
            }
        });

        console.log('反馈组件已初始化');
    }

    // 页面加载完成后初始化
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', initFeedbackWidget);
    } else {
        initFeedbackWidget();
    }
})();

